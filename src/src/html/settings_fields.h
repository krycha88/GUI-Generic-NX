// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <supla/network/esp_web_server.h>
#include <ctype.h>
#include <string.h>

namespace Supla {
namespace Html {

// Inspect streamed controls without retaining HTML or configuration values.
class SettingsFields : public Supla::WebSender {
 public:
  SettingsFields(Supla::WebSender* output = nullptr,
                 ::ESPWebServer* request = nullptr, uint8_t* fields = nullptr)
      : output(output), request(request), fields(fields) {}

  void send(const char* text, int size = -1) override {
    if (output) output->send(text, size);
    if (size < 0) size = strlen(text);
    for (int i = 0; i < size; ++i) consume(text[i]);
  }

  bool valid = true;
  size_t controls = 0;
  uint8_t present = 0;

  void watch(const char* const* names, uint8_t count) {
    watched = names;
    watchCount = count;
  }

 private:
  enum class State { Text, Tag, Attributes, Attribute, AfterAttribute, BeforeValue, Value };
  State state = State::Text;
  Supla::WebSender* output;
  ::ESPWebServer* request;
  uint8_t* fields;
  const char* const* watched = nullptr;
  uint8_t watchCount = 0;
  char tag[12] = {};
  char attribute[20] = {};
  char value[64] = {};
  char name[64] = {};
  size_t length = 0;
  char quote = 0;
  bool closing = false;
  bool control = false;
  bool disabled = false;
  bool optional = false;
  bool ignored = false;
  bool overflow = false;
  const char* rawEnd = nullptr;
  size_t rawMatch = 0;

  void append(char c, char* buffer, size_t size) {
    if (length + 1 < size) {
      buffer[length++] = c;
      buffer[length] = '\0';
    } else {
      overflow = true;
    }
  }

  void beginValue(char c) {
    memset(value, 0, sizeof(value));
    length = 0;
    overflow = false;
    quote = (c == '\'' || c == '"') ? c : 0;
    state = State::Value;
    if (!quote) consume(c);
  }

  void finishAttribute() {
    if (!control) return;
    if (strcmp(attribute, "name") == 0) {
      if (overflow) valid = false;
      memcpy(name, value, sizeof(name));
    } else if (strcmp(attribute, "disabled") == 0) {
      disabled = true;
    } else if (strcmp(attribute, "type") == 0) {
      optional = strcmp(value, "checkbox") == 0 || strcmp(value, "radio") == 0;
      ignored = strcmp(value, "button") == 0 || strcmp(value, "submit") == 0 ||
                strcmp(value, "reset") == 0;
    }
  }

  void finishTag() {
    if (control && !disabled && !ignored && name[0]) {
      ++controls;
      for (uint8_t i = 0; i < watchCount; ++i) {
        if (strcmp(name, watched[i]) == 0) present |= 1u << i;
      }
      if (request) {
        bool found = false;
        for (int i = 0; i < request->args(); ++i) {
          if (request->argName(i) == name) {
            found = true;
            if (fields) fields[i / 8] |= 1u << (i % 8);
          }
        }
        if (!found && !optional &&
            !(strcmp(name, "custom_ca") == 0 && request->uri() == "/")) valid = false;
      }
    }
    if (!closing) {
      if (strcmp(tag, "script") == 0) rawEnd = "</script>";
      if (strcmp(tag, "style") == 0) rawEnd = "</style>";
      rawMatch = 0;
    }
    state = State::Text;
  }

  void finishTagName() {
    control = !closing && (strcmp(tag, "input") == 0 ||
                           strcmp(tag, "select") == 0 ||
                           strcmp(tag, "textarea") == 0);
    state = State::Attributes;
  }

  void consume(char c) {
    if (rawEnd) {
      if (tolower(static_cast<unsigned char>(c)) == rawEnd[rawMatch]) {
        if (!rawEnd[++rawMatch]) {
          rawEnd = nullptr;
          rawMatch = 0;
        }
      } else {
        rawMatch = c == '<' ? 1 : 0;
      }
      return;
    }
    switch (state) {
      case State::Text:
        if (c == '<') {
          memset(tag, 0, sizeof(tag));
          memset(name, 0, sizeof(name));
          length = 0;
          closing = control = disabled = optional = ignored = overflow = false;
          state = State::Tag;
        }
        break;
      case State::Tag:
        if (c == '/' && length == 0) {
          closing = true;
        } else if (isspace(static_cast<unsigned char>(c)) || c == '>') {
          finishTagName();
          if (c == '>') finishTag();
        } else {
          append(tolower(static_cast<unsigned char>(c)), tag, sizeof(tag));
        }
        break;
      case State::Attributes:
        if (c == '>') {
          finishTag();
        } else if (!isspace(static_cast<unsigned char>(c)) && c != '/') {
          memset(attribute, 0, sizeof(attribute));
          memset(value, 0, sizeof(value));
          length = 0;
          overflow = false;
          state = State::Attribute;
          consume(c);
        }
        break;
      case State::Attribute:
        if (c == '=') {
          state = State::BeforeValue;
        } else if (isspace(static_cast<unsigned char>(c))) {
          state = State::AfterAttribute;
        } else if (c == '>' || c == '/') {
          finishAttribute();
          state = State::Attributes;
          consume(c);
        } else {
          append(tolower(static_cast<unsigned char>(c)), attribute, sizeof(attribute));
        }
        break;
      case State::AfterAttribute:
        if (c == '=') {
          state = State::BeforeValue;
        } else if (!isspace(static_cast<unsigned char>(c))) {
          finishAttribute();
          state = State::Attributes;
          consume(c);
        }
        break;
      case State::BeforeValue:
        if (!isspace(static_cast<unsigned char>(c))) beginValue(c);
        break;
      case State::Value:
        if (!quote && !length && (c == '\'' || c == '"')) {
          quote = c;
        } else if ((quote && c == quote) ||
                   (!quote && (isspace(static_cast<unsigned char>(c)) || c == '>'))) {
          finishAttribute();
          state = State::Attributes;
          if (c == '>') consume(c);
        } else {
          append(c, value, sizeof(value));
        }
        break;
    }
  }
};

}
}
