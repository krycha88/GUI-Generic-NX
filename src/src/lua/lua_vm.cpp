// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#if defined(SUPLA_LUA) && (defined(ARDUINO_ARCH_ESP32) || defined(NX_LUA_HOST_TEST))

#include "lua_vm.h"
#include "lua_build_config.h"

#include <stdio.h>
#include <string.h>
#include <new>
#ifdef SUPLA_LUA_TFT
#include <math.h>
#endif

#ifdef ARDUINO_ARCH_ESP32
#include <time.h>
#include <supla/clock/clock.h>
#include <cJSON.h>
#endif

extern "C" {
#include "vendor/lauxlib.h"
#include "vendor/lua.h"
}

namespace NxLua {

Vm::Vm(Clock clock, Reallocate reallocate, bool simulation, Clock budgetClock, Limits limits)
    : clock_(clock), budgetClock_(budgetClock ? budgetClock : clock),
      reallocate_(reallocate), simulation_(simulation), limits_(limits) {}

Vm::~Vm() {
#ifdef ARDUINO_ARCH_ESP32
  releaseHttp();
#endif
  if (notification_) reallocate_(notification_, 0);
  if (state_) lua_close(state_);
}

Vm &Vm::self(lua_State *state) {
  void *user;
  lua_getallocf(state, &user);
  return *static_cast<Vm *>(user);
}

void *Vm::allocate(void *user, void *ptr, size_t oldSize, size_t size) {
  auto &vm = *static_cast<Vm *>(user);
  if (!ptr) oldSize = 0;
  if (!size) {
    vm.reallocate_(ptr, 0);
    vm.used_ -= oldSize;
    return nullptr;
  }
  if (size > oldSize && size - oldSize > vm.limits_.vmBytes - vm.used_) return nullptr;
  auto *result = vm.reallocate_(ptr, size);
  if (result) {
    vm.used_ = vm.used_ - oldSize + size;
    if (vm.peak_ < vm.used_) vm.peak_ = vm.used_;
  }
  return result;
}

void Vm::hook(lua_State *state, lua_Debug *) {
  auto &vm = self(state);
  vm.instructions_ += 100;
  if (vm.instructions_ >= 20000 || vm.budgetClock_() - vm.began_ >= 10)
    luaL_error(state, "execution budget exhausted");
}

void Vm::startBudget() {
  began_ = budgetClock_();
  instructions_ = 0;
  lua_sethook(state_, hook, LUA_MASKCOUNT, 100);
}

#ifdef ARDUINO_ARCH_ESP32
namespace {
int localDate(lua_State *state) {
  const auto days = luaL_optinteger(state, 1, 0);
  luaL_argcheck(state, days >= -366 && days <= 366, 1, "day offset out of range");
  if (!Supla::Clock::IsReady()) return 0;
  const auto now = Supla::Clock::GetTimeStamp();
  struct tm t{};
  if (!localtime_r(&now, &t)) return 0;
  const int hour = t.tm_hour, minute = t.tm_min;
  t.tm_mday += static_cast<int>(days);
  t.tm_hour = 12;
  t.tm_isdst = -1;
  if (mktime(&t) == -1) return 0;
  char date[11];
  if (!strftime(date, sizeof(date), "%Y-%m-%d", &t)) return 0;
  lua_createtable(state, 0, 6);
  lua_pushstring(state, date);
  lua_setfield(state, -2, "date");
  lua_pushinteger(state, t.tm_year + 1900);
  lua_setfield(state, -2, "year");
  lua_pushinteger(state, t.tm_mon + 1);
  lua_setfield(state, -2, "month");
  lua_pushinteger(state, t.tm_mday);
  lua_setfield(state, -2, "day");
  lua_pushinteger(state, hour);
  lua_setfield(state, -2, "hour");
  lua_pushinteger(state, minute);
  lua_setfield(state, -2, "min");
  return 1;
}

int urlEncode(lua_State *state) {
  size_t len;
  const char *s = luaL_checklstring(state, 1, &len);
  luaL_argcheck(state, len <= 1024, 1, "input too long");
  constexpr char hex[] = "0123456789ABCDEF";
  luaL_Buffer buffer;
  luaL_buffinit(state, &buffer);
  for (size_t i = 0; i < len; ++i) {
    const unsigned char c = s[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || (c && strchr("-._~", c))) {
      luaL_addchar(&buffer, c);
    } else {
      luaL_addchar(&buffer, '%');
      luaL_addchar(&buffer, hex[c >> 4]);
      luaL_addchar(&buffer, hex[c & 15]);
    }
  }
  luaL_pushresult(&buffer);
  return 1;
}

int contains(lua_State *state) {
  const char *s = luaL_checkstring(state, 1);
  const char *part = luaL_checkstring(state, 2);
  lua_pushboolean(state, strstr(s, part) != nullptr);
  return 1;
}

void pushJson(lua_State *state, const cJSON *item, const cJSON *filtered) {
  if (cJSON_IsString(item)) lua_pushstring(state, item->valuestring);
  else if (cJSON_IsNumber(item)) lua_pushnumber(state, item->valuedouble);
  else if (cJSON_IsBool(item)) lua_pushboolean(state, cJSON_IsTrue(item));
  else if (cJSON_IsNull(item)) lua_pushnil(state);
  else {
    const bool array = cJSON_IsArray(item);
    luaL_checkstack(state, 3, "JSON depth");
    lua_createtable(state, 0, array ? 0 : cJSON_GetArraySize(item));
    int i = 0;
    for (auto *child = item->child; child; child = child->next) {
      if (item == filtered) {
        auto *field = cJSON_GetObjectItemCaseSensitive(child, lua_tostring(state, 3));
        if (!cJSON_IsString(field) || strcmp(field->valuestring, lua_tostring(state, 4))) continue;
      }
      pushJson(state, child, filtered);
      if (array) lua_rawseti(state, -2, ++i);
      else lua_setfield(state, -2, child->string);
    }
  }
}

int decodeJson(lua_State *state) {
  size_t len;
  const char *s = luaL_checklstring(state, 1, &len);
  if (len > MaxResponse || memchr(s, 0, len)) return 0;
  const char *array = luaL_optstring(state, 2, nullptr);
  if (array) {
    luaL_checkstring(state, 3);
    luaL_checkstring(state, 4);
  }
  // Bound recursion before cJSON touches untrusted input on the Lua task stack.
  int depth = 0, separators = 0;
  bool quoted = false;
  for (size_t i = 0; i < len; ++i) {
    if (quoted && s[i] == '\\') ++i;
    else if (s[i] == '"') quoted = !quoted;
    else if (!quoted && s[i] == ',' && ++separators > 1024) return 0;
    else if (!quoted && (s[i] == '[' || s[i] == '{')) {
      if (++depth > 8) return 0;
    } else if (!quoted && (s[i] == ']' || s[i] == '}') && --depth < 0) return 0;
  }
  if (depth || quoted) return 0;
  lua_settop(state, 4);
  lua_pushcfunction(state, [](lua_State *L) -> int {
    auto *root = static_cast<cJSON *>(lua_touserdata(L, 1));
    const char *key = lua_tostring(L, 2);
    pushJson(L, root, key ? cJSON_GetObjectItemCaseSensitive(root, key) : nullptr);
    return 1;
  });
  cJSON *root = cJSON_ParseWithOpts(s, nullptr, true);
  if (!root) return 0;
  lua_pushlightuserdata(state, root);
  lua_pushvalue(state, 2);
  lua_pushvalue(state, 3);
  lua_pushvalue(state, 4);
  const int status = lua_pcall(state, 4, 1, 0);
  cJSON_Delete(root);
  return status == LUA_OK ? 1 : 0;
}
}  // namespace
#endif

int Vm::install(lua_State *state) {
  const luaL_Reg api[] = {
    {"bind", bind}, {"get", get}, {"on", on}, {"on_start", onStart},
    {"action", action}, {"after", after}, {"cancel", cancel}, {"protect", protect},
    {"log", log}, {"notify", notify},
#ifdef SUPLA_LUA_TFT
    {"tft_page", tftPage}, {"tft_tile", tftTile}, {"tft_set", tftSet}, {"tft_weather", tftWeather},
    {"on_tap", onTap},
#endif
#ifdef ARDUINO_ARCH_ESP32
    {"time", localDate}, {"urlencode", urlEncode}, {"contains", contains},
    {"http", http}, {"json_decode", decodeJson},
#endif
    {nullptr, nullptr}
  };
  luaL_newlib(state, api);
  lua_setglobal(state, "nx");
  return 0;
}

bool Vm::capture(int status) {
  if (status == LUA_OK) return true;
  const char *message = lua_type(state_, -1) == LUA_TSTRING ?
      lua_tostring(state_, -1) : "Lua error";
  snprintf(error_, sizeof(error_), "%s", message);
  lua_pop(state_, 1);
  actionCount_ = 0;
  if (notification_) reallocate_(releaseNotification(), 0);
  return false;
}

bool Vm::load(const char *source, size_t length) {
  if (state_ || !length || length > limits_.sourceBytes || memchr(source, 0, length)) {
    snprintf(error_, sizeof(error_), "invalid script size or contents");
    return false;
  }
  state_ = lua_newstate(allocate, this, clock_());
  if (!state_) {
    snprintf(error_, sizeof(error_), "cannot allocate VM");
    return false;
  }
  lua_pushcfunction(state_, install);
  if (!capture(lua_pcall(state_, 0, 0, 0))) return false;
  if (!capture(luaL_loadbufferx(state_, source, length, "NX", "t"))) return false;
  startBudget();
  return capture(lua_pcall(state_, 0, 0, 0));
}

bool Vm::call(int ref) {
  lua_rawgeti(state_, LUA_REGISTRYINDEX, ref);
  return capture(lua_pcall(state_, 0, 0, 0));
}

bool Vm::step(const Sample *samples, size_t count) {
  if (!state_ || error_[0] || count > MaxSamples) return false;
  bool changed[MaxSubscriptions]{};
  for (size_t i = 0; i < callbackCount_; ++i) {
    for (size_t j = 0; j < count; ++j) {
      const auto &s = samples[j];
      if (s.channel != callbacks_[i].channel || s.identity != callbacks_[i].identity)
        continue;
      // The adapter publishes a fixed field ordering for the life of a VM.
      if (j >= sampleCount_ || samples_[j].valid != s.valid ||
          (s.valid && samples_[j].value != s.value)) changed[i] = true;
    }
  }
  if (count) memcpy(samples_, samples, count * sizeof(*samples));
  sampleCount_ = count;
  startBudget();
#ifdef ARDUINO_ARCH_ESP32
  if (request_ && !pollHttp()) return false;
#endif
  for (size_t i = 0; i < protectionCount_; ++i)
    if (!evaluate(protection_[i], decisions_[i])) return false;
  if (initializing_) {
    initializing_ = false;
    if (startRef_ && !call(startRef_)) return false;
  } else {
    for (size_t i = 0; i < callbackCount_; ++i)
      if (changed[i] && !call(callbacks_[i].ref)) return false;
  }
  const uint32_t now = clock_();
  int due[2]{};
  for (size_t i = 0; i < 2; ++i) {
    auto &timer = timers_[i];
    if (timer.ref && static_cast<int32_t>(now - timer.due) >= 0) {
      due[i] = timer.ref;
      timer = {};
    }
  }
  for (int ref : due) {
    if (!ref) continue;
    const bool success = call(ref);
    luaL_unref(state_, LUA_REGISTRYINDEX, ref);
    if (!success) return false;
  }
  return true;
}

size_t Vm::takeActions(Action *out) {
  memcpy(out, actions_, actionCount_ * sizeof(*out));
  const size_t count = actionCount_;
  actionCount_ = 0;
  return count;
}

void Vm::takeNotification(PushNotification &out) {
  if (notification_) {
    out = *notification_;
    reallocate_(releaseNotification(), 0);
  } else {
    out = {};
  }
}

PushNotification *Vm::releaseNotification() {
  auto *pending = notification_;
  notification_ = nullptr;
  return pending;
}

bool Vm::evaluate(const Protection &protection, Decision &decision) {
  evaluating_ = true;
  dependencies_ = protection.dependencies;
  lua_rawgeti(state_, LUA_REGISTRYINDEX, protection.ref);
  const int status = lua_pcall(state_, 0, 2, 0);
  evaluating_ = false;
  if (!capture(status)) return false;
  size_t resultLength = 0;
  const char *result = lua_type(state_, -2) == LUA_TSTRING ?
      lua_tolstring(state_, -2, &resultLength) : "";
  const bool hasReason = lua_type(state_, -1) == LUA_TSTRING;
  const char *reason = hasReason ? lua_tostring(state_, -1) : "";
  if (strlen(result) != resultLength || (!hasReason && !lua_isnil(state_, -1)) ||
      (strcmp(result, "allow") && strcmp(result, "block") &&
       strcmp(result, "trip") && strcmp(result, "fault"))) {
    result = "fault";
    reason = "invalid protection result";
  }
  decision.channel = bindings_[protection.binding].channel;
  snprintf(decision.result, sizeof(decision.result), "%s", result);
  snprintf(decision.reason, sizeof(decision.reason), "%s", reason);
  lua_pop(state_, 2);
  return true;
}

int Vm::bind(lua_State *state) {
  auto &vm = self(state);
  if (!vm.initializing_ || vm.bindingCount_ >= MaxBindings)
    return luaL_error(state, "bindings must be declared at startup (limit %d)", int(MaxBindings));
  size_t size;
  const char *name = luaL_checklstring(state, 1, &size);
  luaL_argcheck(state, size && size < sizeof(Binding::alias) &&
                !memchr(name, 0, size), 1, "invalid alias");
  const auto number = channel(state, 2);
  const auto token = identity(state, 3);
  for (size_t i = 0; i < vm.bindingCount_; ++i)
    if (!strcmp(vm.bindings_[i].alias, name) || vm.bindings_[i].channel == number)
      return luaL_error(state, "duplicate alias or channel");
  auto &binding = vm.bindings_[vm.bindingCount_++];
  strcpy(binding.alias, name);
  binding.identity = token;
  binding.channel = number;
  binding.output = lua_toboolean(state, 4);
  return 0;
}

uint8_t Vm::bindingIndex(lua_State *state, int index) {
  const auto &vm = self(state);
  const char *name = luaL_checkstring(state, index);
  for (size_t i = 0; i < vm.bindingCount_; ++i)
    if (!strcmp(vm.bindings_[i].alias, name)) return i;
  luaL_argerror(state, index, "unknown alias");
  return 0;
}

int Vm::protect(lua_State *state) {
  auto &vm = self(state);
  if (!vm.simulation_) return luaL_error(state, "protection requires simulation");
  if (!vm.initializing_ || vm.protectionCount_ == 4)
    return luaL_error(state, "register protection during initialization (limit 4)");
  const auto binding = bindingIndex(state, 1);
  luaL_checktype(state, 2, LUA_TTABLE);
  luaL_checktype(state, 3, LUA_TFUNCTION);
  for (size_t i = 0; i < vm.protectionCount_; ++i)
    if (vm.protection_[i].binding == binding)
      return luaL_error(state, "duplicate protected output");
  const auto count = lua_rawlen(state, 2);
  luaL_argcheck(state, count > 0 && count <= MaxBindings, 2, "invalid dependencies");
  uint16_t dependencies = 0;
  for (size_t i = 1; i <= count; ++i) {
    lua_rawgeti(state, 2, i);
    dependencies |= 1U << bindingIndex(state, -1);
    lua_pop(state, 1);
  }
  lua_pushvalue(state, 3);
  const int ref = luaL_ref(state, LUA_REGISTRYINDEX);
  vm.protection_[vm.protectionCount_++] = {ref, binding, dependencies};
  return 0;
}

uint8_t Vm::channel(lua_State *state, int index) {
  const auto value = luaL_checkinteger(state, index);
  luaL_argcheck(state, value >= 0 && value <= 255, index, "channel out of range");
  return static_cast<uint8_t>(value);
}

uint32_t Vm::identity(lua_State *state, int index) {
  const auto value = luaL_checkinteger(state, index);
  luaL_argcheck(state, value > 0 && value <= UINT32_MAX, index, "invalid binding token");
  return static_cast<uint32_t>(value);
}

int Vm::get(lua_State *state) {
  auto &vm = self(state);
  const auto indexOfBinding = bindingIndex(state, 1);
  if (vm.evaluating_ && !(vm.dependencies_ & (1U << indexOfBinding)))
    return luaL_error(state, "undeclared dependency");
  const auto &binding = vm.bindings_[indexOfBinding];
  const auto *name = luaL_checkstring(state, 2);
  const auto phase = luaL_optinteger(state, 3, 0);
  size_t index = 0;
  for (; index < sizeof(FieldNames) / sizeof(FieldNames[0]); ++index)
    if (!strcmp(FieldNames[index], name)) break;
  luaL_argcheck(state, index < sizeof(FieldNames) / sizeof(FieldNames[0]), 2, "unknown field");
  const auto field = static_cast<Field>(index);
  luaL_argcheck(state, field >= Field::Current ? phase >= 1 && phase <= 3 :
                phase == 0, 3, "invalid phase");
  for (size_t i = 0; i < vm.sampleCount_; ++i) {
    const auto &sample = vm.samples_[i];
    if (sample.channel != binding.channel || sample.identity != binding.identity ||
        sample.field != field || sample.phase != phase || !sample.valid) continue;
    if (field == Field::State || field == Field::Open)
      lua_pushboolean(state, sample.value != 0);
    else
      lua_pushnumber(state, sample.value);
    return 1;
  }
  lua_pushnil(state);
  return 1;
}

int Vm::on(lua_State *state) {
  auto &vm = self(state);
  if (!vm.initializing_) return luaL_error(state, "register callbacks during initialization");
  const auto &binding = vm.bindings_[bindingIndex(state, 1)];
  luaL_argcheck(state, !strcmp(luaL_checkstring(state, 2), "change"), 2, "unknown event");
  luaL_checktype(state, 3, LUA_TFUNCTION);
  if (vm.callbackCount_ >= MaxSubscriptions) return luaL_error(state, "subscription limit");
  lua_pushvalue(state, 3);
  const int ref = luaL_ref(state, LUA_REGISTRYINDEX);
  vm.callbacks_[vm.callbackCount_++] = {ref, binding.channel, binding.identity};
  return 0;
}

int Vm::onStart(lua_State *state) {
  auto &vm = self(state);
  if (!vm.initializing_ || vm.startRef_) return luaL_error(state, "one startup callback allowed");
  luaL_checktype(state, 1, LUA_TFUNCTION);
  lua_pushvalue(state, 1);
  vm.startRef_ = luaL_ref(state, LUA_REGISTRYINDEX);
  return 0;
}

#ifdef SUPLA_LUA_TFT
static const char *tileText(lua_State *state, int arg, size_t capacity, bool optional = false) {
  if (optional && lua_isnoneornil(state, arg)) return "";
  luaL_checktype(state, arg, LUA_TSTRING);
  size_t len;
  const char *text = lua_tolstring(state, arg, &len);
  luaL_argcheck(state, (optional || len) && len < capacity && !memchr(text, 0, len) &&
                !strpbrk(text, "\r\n\t"), arg, "invalid TFT text or length");
  return text;
}

TftTiles &Vm::ensureTiles(lua_State *state) {
  if (!tiles_) {
    tiles_ = new (lua_newuserdatauv(state, sizeof(TftTiles), 0)) TftTiles{};
    lua_rawsetp(state, LUA_REGISTRYINDEX, &tiles_);
  }
  tilesChanged_ = true;
  return *tiles_;
}

TftPage &Vm::ensurePage(lua_State *state, uint8_t number) {
  auto &tiles = ensureTiles(state);
  for (uint8_t i = 0; i < tiles.pageCount; ++i)
    if (tiles.pages[i].number == number) return tiles.pages[i];
  if (!initializing_) luaL_error(state, "declare TFT pages at startup");
  if (tiles.pageCount >= MaxTftPages) luaL_error(state, "TFT page limit");
  auto &page = tiles.pages[tiles.pageCount++];
  page.number = number;
  return page;
}

int Vm::tftPage(lua_State *state) {
  auto &vm = self(state);
  if (!vm.initializing_) return luaL_error(state, "declare TFT pages at startup");
  const auto number = luaL_checkinteger(state, 1);
  luaL_argcheck(state, number >= 1 && number <= 32, 1, "TFT page must be 1..32");
  auto &page = vm.ensurePage(state, number);
  if (page.title[0]) return luaL_error(state, "duplicate TFT page");
  strcpy(page.title, tileText(state, 2, sizeof(page.title)));
  return 0;
}

int Vm::tftWeather(lua_State *state) {
  auto &vm = self(state);
  if (vm.evaluating_) return luaL_error(state, "TFT update during protection");
  const auto page = luaL_checkinteger(state, 1);
  luaL_argcheck(state, page >= 1 && page <= 32, 1, "TFT page must be 1..32");
  if (!vm.initializing_ && !vm.tiles_) return luaL_error(state, "declare a TFT page at startup");
  luaL_checktype(state, 2, LUA_TTABLE);
  lua_settop(state, 2);
  Weather data{};
  data.page = page;
  data.updated = vm.clock_();
  const auto number = [state](const char *name, double lo, double hi) {
    lua_getfield(state, -1, name);
    const double n = luaL_checknumber(state, -1);
    if (!isfinite(n) || n < lo || n > hi) luaL_error(state, "invalid weather field %s", name);
    lua_pop(state, 1);
    return n;
  };
  const auto icon = [state]() {
    static const char *const icons[] = {"sun", "partly", "cloud", "rain", "snow", "storm", "fog", nullptr};
    lua_getfield(state, -1, "icon");
    const auto value = static_cast<WeatherIcon>(luaL_checkoption(state, -1, nullptr, icons));
    lua_pop(state, 1);
    return value;
  };
  lua_getfield(state, 2, "city");
  strcpy(data.city, tileText(state, -1, sizeof(data.city)));
  lua_pop(state, 1);
  data.temperature = number("temperature", -100, 100);
  data.humidity = lround(number("humidity", 0, 100));
  data.wind = number("wind", 0, 500);
  data.icon = icon();
  lua_getfield(state, 2, "forecast");
  luaL_checktype(state, -1, LUA_TTABLE);
  for (int i = 0; i < 4; ++i) {
    lua_rawgeti(state, -1, i + 1);
    luaL_checktype(state, -1, LUA_TTABLE);
    auto &day = data.forecast[i];
    lua_getfield(state, -1, "day");
    strcpy(day.day, tileText(state, -1, sizeof(day.day)));
    lua_pop(state, 1);
    day.temperature = number("temperature", -100, 100);
    day.icon = icon();
    lua_pop(state, 1);
  }
  vm.ensurePage(state, page);
  auto &tiles = *vm.tiles_;
  if (tiles.weather.page && tiles.weather.page != page) return luaL_error(state, "one TFT weather page per script");
  for (uint8_t i = 0; i < tiles.count; ++i)
    if (tiles.items[i].page == page) return luaL_error(state, "TFT page already contains tiles");
  tiles.weather = data;
  return 0;
}

int Vm::tftTile(lua_State *state) {
  auto &vm = self(state);
  if (!vm.initializing_) return luaL_error(state, "declare TFT tiles at startup");
  const char *id = tileText(state, 1, sizeof(TftTile::id));
  const auto page = luaL_checkinteger(state, 2);
  const auto slot = luaL_checkinteger(state, 3);
  const char *title = tileText(state, 4, sizeof(TftTile::title));
  luaL_argcheck(state, page >= 1 && page <= 32, 2, "TFT page must be 1..32");
  luaL_argcheck(state, slot >= 1 && slot <= 8, 3, "TFT slot must be 1..8");
  static const char *const icons[] = {"none", "temperature", "humidity", "light", "power", nullptr};
  const auto icon = static_cast<TileIcon>(luaL_checkoption(state, 5, "none", icons));
  vm.ensurePage(state, page);
  auto &tiles = *vm.tiles_;
  if (tiles.weather.page == page) return luaL_error(state, "TFT page already contains weather");
  if (tiles.count >= 4) return luaL_error(state, "TFT tile limit");
  for (uint8_t i = 0; i < tiles.count; ++i) {
    const auto &tile = tiles.items[i];
    if (!strcmp(tile.id, id) || (tile.page == page && tile.slot == slot))
      return luaL_error(state, "duplicate TFT id or slot");
  }
  auto &tile = tiles.items[tiles.count++];
  strcpy(tile.id, id);
  strcpy(tile.title, title);
  tile.page = page;
  tile.slot = slot;
  tile.style = TileStyle::Offline;
  tile.icon = icon;
  return 0;
}

int Vm::onTap(lua_State *state) {
  auto &vm = self(state);
  if (!vm.initializing_) return luaL_error(state, "register TFT taps at startup");
  const char *id = tileText(state, 1, sizeof(TftTile::id));
  luaL_checktype(state, 2, LUA_TFUNCTION);
  if (vm.tiles_) {
    for (uint8_t i = 0; i < vm.tiles_->count; ++i) {
      auto &tile = vm.tiles_->items[i];
      if (strcmp(tile.id, id)) continue;
      if (tile.tappable) return luaL_error(state, "duplicate TFT tap");
      lua_pushvalue(state, 2);
      vm.tapRefs_[i] = luaL_ref(state, LUA_REGISTRYINDEX);
      tile.tappable = true;
      return 0;
    }
  }
  return luaL_error(state, "unknown TFT tile");
}

bool Vm::dispatchTap(uint8_t index) {
  return tiles_ && index < tiles_->count && tapRefs_[index] && call(tapRefs_[index]);
}

int Vm::tftSet(lua_State *state) {
  auto &vm = self(state);
  if (vm.evaluating_) return luaL_error(state, "TFT update during protection");
  const char *id = tileText(state, 1, sizeof(TftTile::id));
  TftTile *tile = nullptr;
  if (vm.tiles_) {
    for (uint8_t i = 0; i < vm.tiles_->count; ++i)
      if (!strcmp(vm.tiles_->items[i].id, id)) tile = &vm.tiles_->items[i];
  }
  if (!tile) return luaL_error(state, "unknown TFT tile");
  const char *unit = tileText(state, 3, sizeof(TftTile::unit), true);
  static const char *const styles[] = {"normal", "ok", "info", "warn", "alert", "offline", nullptr};
  auto style = static_cast<TileStyle>(luaL_checkoption(state, 4, "normal", styles));
  char number[sizeof(TftTile::value)];
  const char *value = "";
  if (lua_isnil(state, 2)) {
    unit = "";
    style = TileStyle::Offline;
  } else if (lua_type(state, 2) == LUA_TNUMBER) {
    const auto n = lua_tonumber(state, 2);
    luaL_argcheck(state, isfinite(n), 2, "invalid TFT number");
    snprintf(number, sizeof(number), "%.6g", double(n));
    value = number;
  } else {
    value = tileText(state, 2, sizeof(TftTile::value));
  }
  if (tile->style != style || strcmp(tile->value, value) || strcmp(tile->unit, unit)) {
    tile->style = style;
    strcpy(tile->value, value);
    strcpy(tile->unit, unit);
    vm.tilesChanged_ = true;
  }
  return 0;
}
#endif

int Vm::action(lua_State *state) {
  auto &vm = self(state);
  if (vm.initializing_ || vm.evaluating_) return luaL_error(state, "action outside callback");
  const auto &binding = vm.bindings_[bindingIndex(state, 1)];
  luaL_argcheck(state, binding.output, 1, "alias has no action permission");
  const auto *name = luaL_checkstring(state, 2);
  const bool on = !strcmp(name, "on");
  luaL_argcheck(state, on || !strcmp(name, "off"), 2, "unknown action");
  const bool queued = vm.actionCount_ < MaxActions;
  if (queued)
    vm.actions_[vm.actionCount_++] = {binding.identity, vm.clock_(), binding.channel, on};
  lua_pushboolean(state, queued);
  return 1;
}

int Vm::notify(lua_State *state) {
  auto &vm = self(state);
  if (vm.initializing_ || vm.evaluating_)
    return luaL_error(state, "notification outside callback");
  size_t titleLength, messageLength;
  luaL_checktype(state, 1, LUA_TSTRING);
  luaL_checktype(state, 2, LUA_TSTRING);
  const char *title = luaL_checklstring(state, 1, &titleLength);
  const char *message = luaL_checklstring(state, 2, &messageLength);
  luaL_argcheck(state, titleLength > 0 && titleLength < sizeof(PushNotification::title) &&
                !memchr(title, 0, titleLength), 1, "invalid notification title");
  luaL_argcheck(state, messageLength > 0 && messageLength < sizeof(PushNotification::message) &&
                !memchr(message, 0, messageLength), 2, "invalid notification message");
  void *storage = vm.notification_ ? nullptr : vm.reallocate_(nullptr, sizeof(PushNotification));
  if (storage) {
    vm.notification_ = new (storage) PushNotification{};
    vm.notification_->requestedAt = vm.clock_();
    memcpy(vm.notification_->title, title, titleLength + 1);
    memcpy(vm.notification_->message, message, messageLength + 1);
  }
  lua_pushboolean(state, storage != nullptr);
  return 1;
}

const char *Vm::timerId(lua_State *state) {
  size_t size;
  const char *id = luaL_checklstring(state, 1, &size);
  luaL_argcheck(state, size > 0 && size < 16 && !memchr(id, 0, size), 1, "invalid timer id");
  return id;
}

int Vm::after(lua_State *state) {
  auto &vm = self(state);
  if (vm.initializing_ || vm.evaluating_) return luaL_error(state, "timer outside callback");
  const auto *id = timerId(state);
  const auto delay = luaL_checkinteger(state, 2);
  luaL_argcheck(state, delay > 0 && delay <= INT32_MAX, 2, "delay out of range");
  luaL_checktype(state, 3, LUA_TFUNCTION);
  Timer *available = nullptr;
  for (auto &timer : vm.timers_) {
    if (timer.ref && !strcmp(timer.id, id)) {
      lua_pushboolean(state, false);
      return 1;
    }
    if (!timer.ref) available = &timer;
  }
  if (available) {
    lua_pushvalue(state, 3);
    available->ref = luaL_ref(state, LUA_REGISTRYINDEX);
    available->due = vm.clock_() + static_cast<uint32_t>(delay);
    strcpy(available->id, id);
  }
  lua_pushboolean(state, available != nullptr);
  return 1;
}

int Vm::cancel(lua_State *state) {
  auto &vm = self(state);
  if (vm.initializing_ || vm.evaluating_) return luaL_error(state, "timer outside callback");
  const auto *id = timerId(state);
  for (auto &timer : vm.timers_) {
    if (!timer.ref || strcmp(timer.id, id)) continue;
    luaL_unref(state, LUA_REGISTRYINDEX, timer.ref);
    timer = {};
    break;
  }
  return 0;
}

int Vm::log(lua_State *state) {
  auto &vm = self(state);
  if (vm.initializing_ || vm.evaluating_) return luaL_error(state, "log outside callback");
  snprintf(vm.log_, sizeof(vm.log_), "%s", luaL_checkstring(state, 1));
  return 0;
}

}  // namespace NxLua
#endif
