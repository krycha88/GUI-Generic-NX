// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>

namespace DirectLinks {

enum Type : uint8_t { Disabled, Temperature, TempHumidity, Pressure, Meter1, Meter3, Distance, Depth, GeneralMeasurement, ImpulseCounter };

struct Phase {
  double voltage = 0, current = 0, active = 0, reactive = 0, apparent = 0, factor = 0;
  uint64_t energy = 0;
  uint8_t fields = 0, seen = 0;
};

class Parser {
 public:
  explicit Parser(Type expected = Disabled) : expectedType(expected) {}
  bool connected = false;
  double temperature = 0, humidity = 0, value = 0, distance = 0, depthValue = 0, calculatedValue = 0;
  char unit[15] = {};
  bool hasUnit() const { return unitSeen; }
  Phase phases[3];
  uint8_t phaseCount = 0;

  bool feed(char c) {
    if (failed) return false;
    if (mode == 1) {
      if (unicode) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
          return fail();
        unicodeValue = unicodeValue * 16 + (c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
        if (--unicode == 0) {
          if (!isKey && frames[level - 1].role == Root && frames[level - 1].key == Unit && unicodeValue >= 128) {
            if (unicodeValue >= 0xD800 && unicodeValue <= 0xDFFF) return fail();
            if (unicodeValue >= 0x800) append(static_cast<char>(0xE0 | (unicodeValue >> 12)));
            append(static_cast<char>((unicodeValue < 0x800 ? 0xC0 : 0x80) | ((unicodeValue >> 6) & 0x3F)));
            append(static_cast<char>(0x80 | (unicodeValue & 0x3F)));
          } else append(unicodeValue >= 32 && unicodeValue < 128 ? static_cast<char>(unicodeValue) : '?');
        }
        return true;
      }
      if (escaped) {
        escaped = false;
        if (c == 'u') { unicode = 4; unicodeValue = 0; return true; }
        if (!strchr("\"\\/bfnrt", c)) return fail();
        append(c == '"' || c == '\\' || c == '/' ? c : '?');
        return true;
      }
      if (c == '\\') { escaped = true; return true; }
      if (c == '"') {
        mode = 0;
        token[length] = 0;
        if (isKey) {
          Frame &f = frames[level - 1];
          f.key = overflow ? Unknown : keyFor(token);
          if (f.role == Root && f.key == Calculated && expectedType != ImpulseCounter) f.key = Unknown;
          if (f.role == Root && f.key == Unit && expectedType != GeneralMeasurement && expectedType != ImpulseCounter) f.key = Unknown;
          f.state = 1;
          return true;
        }
        return scalar(true);
      }
      if (static_cast<unsigned char>(c) < 32) return fail();
      append(c);
      return true;
    }
    if (mode == 2) {
      if (!space(c) && c != ',' && c != ']' && c != '}') {
        append(c);
        return !overflow || fail();
      }
      mode = 0;
      token[length] = 0;
      if (!scalar(false)) return false;
    }
    if (space(c)) return true;
    if (done) return fail();
    if (!level) {
      if (c != '{') return fail();
      frames[level++] = {'{', 0, Root, Unknown, 0};
      return true;
    }
    Frame &f = frames[level - 1];
    if (c == '}' || c == ']') {
      if ((c == '}' && f.kind != '{') || (c == ']' && f.kind != '[') ||
          (f.state != 0 && f.state != 3)) return fail();
      level--;
      if (!level) done = true;
      else completeValue();
      return true;
    }
    if (f.state == 1) {
      if (c != ':') return fail();
      f.state = 2;
      return true;
    }
    if (f.state == 3) {
      if (c != ',') return fail();
      f.state = 4;
      return true;
    }
    isKey = f.kind == '{' && (f.state == 0 || f.state == 4);
    if (isKey && c != '"') return fail();
    if (c == '"') { mode = 1; length = 0; overflow = false; return true; }
    if (c == '{' || c == '[') {
      if (level == sizeof(frames) / sizeof(frames[0])) return fail();
      uint8_t role = Other, index = 0;
      if (f.role == Root && f.key == Phases) {
        if (c != '[' || (rootFields & (1U << Phases))) return fail();
        rootFields |= 1U << Phases;
        role = PhaseArray;
      } else if (f.role == PhaseArray) {
        if (c != '{' || phaseCount == 3) return fail();
        role = PhaseObject;
        index = phaseCount++;
      } else if (relevant(f)) return fail();
      frames[level++] = {c, 0, role, Unknown, index};
      return true;
    }
    mode = 2;
    length = 0;
    overflow = false;
    append(c);
    return true;
  }

  bool finish(Type type) {
    if (!feed(' ') || !done || mode || !(rootFields & (1U << Connected))) return false;
    if (!connected) return true;
    switch (type) {
      case Temperature: return has(Temp);
      case TempHumidity: return has(Temp) && has(Hum);
      case Pressure: return has(Value) && value >= 0;
      case GeneralMeasurement: return has(Value);
      case ImpulseCounter: return has(Calculated);
      case Distance: return has(Dist);
      case Depth: return has(Deep);
      case Meter1:
        return has(Phases) && phaseCount && phases[0].fields;
      case Meter3:
        if (!has(Phases) || !phaseCount) return false;
        for (uint8_t i = 0; i < phaseCount; i++)
          if (!phases[i].fields || phases[i].fields != phases[0].fields) return false;
        return true;
      default: return false;
    }
  }

 private:
  enum Key : uint8_t { Unknown, Connected, Temp, Hum, Value, Dist, Deep, Calculated, Phases,
                       Voltage, Current, Active, Reactive, Apparent, Factor, Energy, Unit };
  enum Role : uint8_t { Other, Root, PhaseArray, PhaseObject };
  struct Frame { char kind; uint8_t state, role, key, index; };
  Frame frames[8] = {};
  char token[64] = {};
  uint16_t rootFields = 0, unavailable = 0, unicodeValue = 0;
  Type expectedType;
  uint8_t level = 0, mode = 0, length = 0, unicode = 0;
  bool failed = false, done = false, isKey = false, escaped = false, overflow = false;
  bool unitSeen = false;

  bool fail() { failed = true; return false; }
  static bool space(char c) { return c == ' ' || c == '\r' || c == '\n' || c == '\t'; }
  bool has(Key key) const { return (rootFields & (1U << key)) && !(unavailable & (1U << key)); }
  void append(char c) {
    if (length < sizeof(token) - 1) token[length++] = c;
    else overflow = true;
  }
  void completeValue() { frames[level - 1].state = 3; }
  static bool relevant(const Frame &f) {
    return (f.role == Root && ((f.key >= Connected && f.key <= Phases) || f.key == Unit)) ||
           (f.role == PhaseObject && f.key >= Voltage && f.key <= Energy) || f.role == PhaseArray;
  }
  static Key keyFor(const char *s) {
    if (!strcmp(s, "connected")) return Connected;
    if (!strcmp(s, "temperature")) return Temp;
    if (!strcmp(s, "humidity")) return Hum;
    if (!strcmp(s, "value")) return Value;
    if (!strcmp(s, "distance")) return Dist;
    if (!strcmp(s, "depth")) return Deep;
    if (!strcmp(s, "calculatedValue")) return Calculated;
    if (!strcmp(s, "unit")) return Unit;
    if (!strcmp(s, "phases")) return Phases;
    if (!strcmp(s, "voltage")) return Voltage;
    if (!strcmp(s, "current")) return Current;
    if (!strcmp(s, "powerActive")) return Active;
    if (!strcmp(s, "powerReactive")) return Reactive;
    if (!strcmp(s, "powerApparent")) return Apparent;
    if (!strcmp(s, "powerFactor")) return Factor;
    if (!strcmp(s, "totalForwardActiveEnergy")) return Energy;
    return Unknown;
  }
  static bool number(const char *s) {
    size_t i = s[0] == '-' ? 1 : 0;
    if (s[i] == '0') i++;
    else {
      if (s[i] < '1' || s[i] > '9') return false;
      for (; s[i] >= '0' && s[i] <= '9'; i++) {}
    }
    if (s[i] == '.') {
      i++;
      if (s[i] < '0' || s[i] > '9') return false;
      for (; s[i] >= '0' && s[i] <= '9'; i++) {}
    }
    if (s[i] == 'e' || s[i] == 'E') {
      i++;
      if (s[i] == '+' || s[i] == '-') i++;
      if (s[i] < '0' || s[i] > '9') return false;
      for (; s[i] >= '0' && s[i] <= '9'; i++) {}
    }
    return s[i] == 0;
  }
  static bool energyValue(const char *s, uint64_t &out) {
    if (*s == '-') return false;
    const char *e = strchr(s, 'e');
    if (!e) e = strchr(s, 'E');
    long exponent = e ? strtol(e + 1, nullptr, 10) : 0;
    if (exponent < -64 || exponent > 64) return false;
    size_t end = e ? static_cast<size_t>(e - s) : strlen(s);
    const char *dot = strchr(s, '.');
    long decimal = dot ? dot - s : static_cast<long>(end);
    long digits = decimal + exponent + 5;
    out = 0;
    long written = 0;
    for (size_t i = 0; i < end && written < digits; i++) {
      if (s[i] == '.') continue;
      uint8_t d = s[i] - '0';
      if (out > (UINT64_MAX - d) / 10) return false;
      out = out * 10 + d;
      written++;
    }
    for (; written < digits; written++) {
      if (out > UINT64_MAX / 10) return false;
      out *= 10;
    }
    return true;
  }
  bool scalar(bool string) {
    Frame &f = frames[level - 1];
    if (f.role == Root && f.key == Unit) {
      if (unitSeen || overflow || (string ? length >= sizeof(unit) : strcmp(token, "null") != 0)) return fail();
      if (string) memcpy(unit, token, length + 1);
      unitSeen = true;
      completeValue();
      return true;
    }
    bool numeric = !string && number(token);
    if (!string && !numeric && strcmp(token, "true") && strcmp(token, "false") && strcmp(token, "null")) return fail();
    if (relevant(f)) {
      if (string || overflow || f.role == PhaseArray || f.key == Phases) return fail();
      if (f.role == Root) {
        uint16_t bit = 1U << f.key;
        if (rootFields & bit) return fail();
        rootFields |= bit;
        if (f.key == Connected) {
          if (strcmp(token, "true") && strcmp(token, "false")) return fail();
          connected = !strcmp(token, "true");
        } else {
          if (!strcmp(token, "null")) {
            unavailable |= bit;
            completeValue();
            return true;
          }
          double v = strtod(token, nullptr);
          if (!numeric || !isfinite(v)) return fail();
          switch (f.key) {
            case Temp: if (v < -273.15 || v > 10000) return fail(); temperature = v; break;
            case Hum: if (v < 0 || v > 100) return fail(); humidity = v; break;
            case Value: value = v; break;
            case Dist: if (v < 0) return fail(); distance = v; break;
            case Deep: if (v < 0) return fail(); depthValue = v; break;
            case Calculated: calculatedValue = v; break;
          }
        }
      } else {
        Phase &p = phases[f.index];
        uint8_t bit = 1U << (f.key - Voltage);
        if (p.seen & bit) return fail();
        p.seen |= bit;
        if (!strcmp(token, "null")) { completeValue(); return true; }
        if (!numeric) return fail();
        p.fields |= bit;
        double v = strtod(token, nullptr);
        if (!isfinite(v)) return fail();
        switch (f.key) {
          case Voltage: if (v < 0 || v > 655.35) return fail(); p.voltage = v; break;
          case Current: if (v < 0 || v > 4294967.295) return fail(); p.current = v; break;
          case Active: case Reactive: case Apparent:
            if (fabs(v) > 21474836.0 || (f.key == Apparent && v < 0)) return fail();
            if (f.key == Active) p.active = v;
            if (f.key == Reactive) p.reactive = v;
            if (f.key == Apparent) p.apparent = v;
            break;
          case Factor: if (v < -1 || v > 1) return fail(); p.factor = v; break;
          case Energy: if (!energyValue(token, p.energy)) return fail(); break;
        }
      }
    }
    completeValue();
    return true;
  }
};

}  // namespace DirectLinks
