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
#include <stdlib.h>
#include <initializer_list>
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
  constexpr int MaxInstructions = 20000;
  auto &vm = self(state);
  int maxTimeMs = 30;
#if defined(SUPLA_LUA_TFT) && defined(CONFIG_IDF_TARGET_ESP32C6)
  if (vm.initializing_ && vm.limits_.vmBytes == CanvasLimits.vmBytes) maxTimeMs = 150;
#endif
  vm.instructions_ += 100;
  const uint32_t elapsed = vm.budgetClock_() - vm.began_;
  const bool instructionLimit = vm.instructions_ >= MaxInstructions;
  if (instructionLimit || elapsed >= uint32_t(maxTimeMs))
    luaL_error(state, "%s budget exhausted (%d/%d ms, %d/%d instructions)",
               instructionLimit ? "instruction" : "time", int(elapsed), maxTimeMs,
               int(vm.instructions_), MaxInstructions);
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
#ifdef SUPLA_LUA_TFT
  if (limits_.vmBytes == CanvasLimits.vmBytes) {
    lua_pushcfunction(state_, installCanvas);
    if (!capture(lua_pcall(state_, 0, 0, 0))) return false;
  }
#endif
  if (!capture(luaL_loadbufferx(state_, source, length, "NX", "t"))) return false;
  startBudget();
  if (!capture(lua_pcall(state_, 0, 0, 0))) return false;
#if defined(SUPLA_LUA_TFT) && defined(CONFIG_IDF_TARGET_ESP32C6)
  if (canvas_ && !simulation_) lua_gc(state_, LUA_GCCOLLECT);
#endif
  return true;
}

bool Vm::call(int ref) {
  lua_rawgeti(state_, LUA_REGISTRYINDEX, ref);
  return capture(lua_pcall(state_, 0, 0, 0));
}

bool Vm::step(const Sample *samples, size_t count) {
  if (!state_ || error_[0] || count > MaxSamples) return false;
  bool changed[MaxSubscriptions]{};
  for (size_t i = 0; i < callbackCount_; ++i) {
    if (callbacks_[i].event) continue;
    const auto &binding = bindings_[callbacks_[i].binding];
    for (size_t j = 0; j < count; ++j) {
      const auto &s = samples[j];
      if (s.channel != binding.channel || s.identity != binding.identity)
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

#ifdef SUPLA_BUTTON
uint8_t buttonEvent(const char *name) {
  if (!strcmp(name, "click")) return Click;
  if (!strcmp(name, "double_click")) return DoubleClick;
  if (!strcmp(name, "hold")) return Hold;
  return 0;
}

bool Vm::dispatchButtons(const uint8_t *events) {
  for (size_t i = 0; i < callbackCount_; ++i) {
    const auto &callback = callbacks_[i];
    if ((events[callback.binding] & callback.event) && !call(callback.ref)) return false;
  }
  return true;
}
#endif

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
    if (isBooleanField(field))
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
  const auto index = bindingIndex(state, 1);
  const auto *name = luaL_checkstring(state, 2);
#ifdef SUPLA_BUTTON
  const uint8_t event = buttonEvent(name);
#else
  constexpr uint8_t event = 0;
#endif
  luaL_argcheck(state, event || !strcmp(name, "change"), 2, "unknown event");
  luaL_checktype(state, 3, LUA_TFUNCTION);
  if (vm.callbackCount_ >= MaxSubscriptions) return luaL_error(state, "subscription limit");
  lua_pushvalue(state, 3);
  const int ref = luaL_ref(state, LUA_REGISTRYINDEX);
#ifdef SUPLA_BUTTON
  vm.bindings_[index].buttonEvents |= event;
#endif
  vm.callbacks_[vm.callbackCount_++] = {ref, index, event};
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

int Vm::ticks(lua_State *state) {
  const uint32_t now = self(state).clock_();
  lua_pushinteger(state, now - uint32_t(luaL_optinteger(state, 1, 0)));
  return 1;
}

int Vm::storage(lua_State *state) {
  auto &vm = self(state);
  auto &data = vm.stored;
  const bool write = lua_toboolean(state, 1);
  size_t len;
  const char *key = luaL_checklstring(state, 2, &len);
  luaL_argcheck(state, len && len <= sizeof(data.bytes) - 5, 2, "invalid storage key");
  const bool match = data.size == len + 5 && data.bytes[0] == 1 && !memcmp(data.bytes + 1, key, len);
  int32_t value;
  if (!write) {
    if (match) {
      memcpy(&value, data.bytes + 1 + len, sizeof(value));
      lua_pushinteger(state, value);
    } else {
      lua_settop(state, 3);
    }
  } else {
    const auto n = luaL_checkinteger(state, 3);
    if (vm.initializing_ || vm.evaluating_ || vm.simulation_ || n < INT32_MIN || n > INT32_MAX) {
      lua_pushboolean(state, false);
      return 1;
    }
    value = n;
    if (!match || memcmp(data.bytes + 1 + len, &value, sizeof(value))) {
      data.size = len + 5;
      data.bytes[0] = 1;
      memcpy(data.bytes + 1, key, len);
      memcpy(data.bytes + 1 + len, &value, sizeof(value));
      vm.saveNumber = true;
    }
    lua_pushboolean(state, true);
  }
  return 1;
}

int Vm::installCanvas(lua_State *state) {
  static const char helpers[] = R"lua(
local page,update,event,ticks,store,kind,fail,log,protected=...
type=kind
function assert(ok,msg) if not ok then fail(msg) end return ok end
local function nextIndex(t,i)
  i=i+1
  if t[i]~=nil then return i,t[i] end
end
function ipairs(t) return nextIndex,t,0 end
local seed=1
math={
  min=function(a,b) if a<b then return a else return b end end,
  max=function(a,b) if a>b then return a else return b end end,
  floor=function(a) return a//1 end,
  randomseed=function(a,b) seed=(a ~ (b or 0)) & 0x7fffffff end,
  random=function(n)
    seed=(seed*1103515245+12345) & 0x7fffffff
    return 1+(seed>>8)%n
  end
}
local get=function(k,d) return store(false,k,d) end
local set=function(k,v) return store(true,k,v) end
local randomseed=math.randomseed
function pcall(fn,...)
  if fn==get or fn==set or fn==randomseed then return protected(fn,...) end
  return false,"unsupported protected call"
end
print=log
local tilePage,tileSet,tileTap,after=nx.tft_page,nx.tft_set,nx.on_tap,nx.after
function nx.tft_page(p,layout)
  if kind(layout)=="table" then return page(p,layout) end
  return tilePage(p,layout)
end
function nx.tft_set(id,...)
  if kind(id)=="number" then return update(id,...) end
  return tileSet(id,...)
end
function nx.on_tap(id,f)
  if kind(id)=="number" then return event(id,f,false) end
  return tileTap(id,f)
end
function nx.tft_show(p) return page(p) end
function nx.tft_title(p,t,c) return page(p,t,c) end
function nx.on_swipe(p,f) event(p,f,true) end
nx.storage={get=get,set=set}
nx.tick_ms=ticks
nx.elapsed_ms=ticks
function nx.uptime_s() return ticks()//1000 end
local serial=0
function nx.after(ms,fn,callback)
  if kind(ms)~="number" or callback~=nil then return after(ms,fn,callback) end
  serial=(serial+1)%1000000000
  local id="nx"..serial
  if after(id,ms,fn) then return id end
end
)lua";
  if (luaL_loadbufferx(state, helpers, sizeof(helpers) - 1, "TFT", "t")) return lua_error(state);
  lua_pushcfunction(state, canvasPage);
  lua_pushcfunction(state, canvasSet);
  lua_pushcfunction(state, canvasEvent);
  lua_pushcfunction(state, ticks);
  lua_pushcfunction(state, storage);
  lua_pushliteral(state, "");
  lua_newtable(state);
  lua_newtable(state);
  lua_pushcfunction(state, [](lua_State *s) -> int {
    size_t len;
    const char *text = luaL_checklstring(s, 1, &len);
    const auto first = luaL_checkinteger(s, 2);
    const auto last = luaL_optinteger(s, 3, len);
    luaL_argcheck(s, first >= 1 && last >= first && uint64_t(last) <= len, 2, "invalid substring");
    lua_pushlstring(s, text + first - 1, last - first + 1);
    return 1;
  });
  lua_setfield(state, -2, "sub");
  lua_setfield(state, -2, "__index");
  lua_setmetatable(state, -2);
  lua_pop(state, 1);
  lua_pushcfunction(state, [](lua_State *s) -> int {
    lua_pushstring(s, luaL_typename(s, 1));
    return 1;
  });
  lua_pushcfunction(state, [](lua_State *s) -> int { return luaL_error(s, "%s", luaL_optstring(s, 1, "assertion failed")); });
  lua_pushcfunction(state, [](lua_State *s) -> int {
    auto &vm = self(s);
    if (!vm.evaluating_) snprintf(vm.log_, sizeof(vm.log_), "%s", luaL_checkstring(s, 1));
    return 0;
  });
  lua_pushcfunction(state, [](lua_State *s) -> int {
    const int status = lua_pcall(s, lua_gettop(s) - 1, LUA_MULTRET, 0);
    lua_pushboolean(s, status == LUA_OK);
    lua_insert(s, 1);
    return lua_gettop(s);
  });
  lua_call(state, 9, 0);
  return 0;
}

static uint16_t rgb(lua_State *s, int index) {
  size_t len;
  const char *hex = luaL_checklstring(s, index, &len);
  if (len != 7 || hex[0] != '#' || strspn(hex + 1, "0123456789abcdefABCDEF") != 6)
    luaL_error(s, "expected #RRGGBB");
  const unsigned value = strtoul(hex + 1, nullptr, 16);
  return ((value >> 8) & 0xf800) | ((value >> 5) & 0x7e0) | ((value >> 3) & 31);
}

static uint16_t fieldColor(lua_State *s, int index, const char *key, uint16_t fallback) {
  lua_getfield(s, index, key);
  const auto color = lua_isnil(s, -1) ? fallback : rgb(s, -1);
  lua_pop(s, 1);
  return color;
}

static void blockData(lua_State *s, int index, Canvas &c, Block &b) {
  b.bg = fieldColor(s, index, "bg", b.bg);
  b.border = fieldColor(s, index, "border", b.border);
  lua_getfield(s, index, b.cols ? "rows" : "items");
  luaL_checktype(s, -1, LUA_TTABLE);
  const size_t count = lua_rawlen(s, -1);
  if (b.cols) {
    if (count != b.rows) luaL_error(s, "invalid row count");
    for (unsigned y = 0; y < count; ++y) {
      lua_rawgeti(s, -1, y + 1);
      luaL_checktype(s, -1, LUA_TTABLE);
      if (lua_rawlen(s, -1) != b.cols) luaL_error(s, "invalid column count");
      for (unsigned x = 0; x < b.cols; ++x) {
        lua_rawgeti(s, -1, x + 1);
        c.colors[b.offset + y * b.cols + x] = fieldColor(s, -1, "bg", b.bg);
        lua_pop(s, 1);
      }
      lua_pop(s, 1);
    }
  } else {
    if (!count || count > 4) luaL_error(s, "invalid item count");
    for (unsigned i = 0; i < count; ++i) {
      auto &line = b.text[i];
      lua_rawgeti(s, -1, i + 1);
      const bool table = lua_istable(s, -1);
      line.color = table ? fieldColor(s, -1, "color", 0xffff) : 0xffff;
      if (table) lua_getfield(s, -1, "text");
      size_t len;
      const char *value = luaL_checklstring(s, -1, &len);
      if (len >= sizeof(line.text) || memchr(value, 0, len)) luaL_error(s, "invalid text");
      char *out = line.text;
      for (size_t j = 0; j < len; ++j) {
        if (j + 3 <= len && (!memcmp(value + j, "\u25C0", 3) || !memcmp(value + j, "\u25B6", 3) ||
                             !memcmp(value + j, "\u25BC", 3) || !memcmp(value + j, "\u21BB", 3))) {
          const auto code = uint8_t(value[j + 2]);
          *out++ = code == 0x80 ? '<' : code == 0xb6 ? '>' : code == 0xbc ? 'v' : 'R';
          j += 2;
        } else {
          *out++ = value[j];
        }
      }
      *out = 0;
      lua_pop(s, table ? 2 : 1);
    }
    b.lines = count;
  }
  lua_pop(s, 1);
  ++b.revision;
}

int Vm::canvasPage(lua_State *s) {
  auto &vm = self(s);
  const auto page = luaL_checkinteger(s, 1);
  if (vm.evaluating_ || page < 1 || page > 32) return luaL_error(s, "invalid canvas page");
  if (lua_istable(s, 2)) {
    if (!vm.initializing_ || vm.canvas_) return luaL_error(s, "declare one canvas at startup");
    auto &info = vm.ensurePage(s, page);
    if (info.title[0]) return luaL_error(s, "duplicate page");
    vm.canvas_ = new (lua_newuserdatauv(s, sizeof(Canvas), 0)) Canvas{};
    lua_rawsetp(s, LUA_REGISTRYINDEX, &vm.canvas_);
    auto &c = *vm.canvas_;
    c.page = page;
    vm.tiles_->canvasPage = page;
    lua_getfield(s, 2, "title");
    strcpy(info.title, tileText(s, -1, sizeof(info.title)));
    strcpy(c.title, info.title);
    lua_pop(s, 1);
    c.bg = fieldColor(s, 2, "background_color", 0);
    c.titleColor = fieldColor(s, 2, "title_color", 0xffff);
    lua_getfield(s, 2, "grid");
    const auto grid = luaL_checkinteger(s, -1);
    if (grid < 1 || grid > 16) return luaL_error(s, "grid must be 1..16");
    c.grid = grid;
    lua_pop(s, 1);
    lua_getfield(s, 2, "blocks");
    luaL_checktype(s, -1, LUA_TTABLE);
    const auto count = lua_rawlen(s, -1);
    if (!count || count > 12) return luaL_error(s, "invalid block count");
    for (unsigned i = 0; i < count; ++i) {
      auto &b = c.blocks[i];
      lua_rawgeti(s, -1, i + 1);
      const int index = lua_gettop(s);
      lua_getfield(s, index, "id");
      strcpy(b.id, tileText(s, -1, sizeof(b.id)));
      for (unsigned j = 0; j < i; ++j)
        if (!strcmp(c.blocks[j].id, b.id)) return luaL_error(s, "duplicate block");
      lua_pop(s, 1);
      lua_getfield(s, index, "at");
      luaL_checktype(s, -1, LUA_TTABLE);
      int component = 0;
      for (auto *part : {&b.x, &b.y, &b.w, &b.h}) {
        lua_rawgeti(s, -1, ++component);
        const auto n = luaL_checkinteger(s, -1);
        if (n < 1 || n > grid) return luaL_error(s, "invalid coordinates");
        *part = n;
        lua_pop(s, 1);
      }
      --b.x;
      --b.y;
      if (b.x + b.w > grid || b.y + b.h > grid) return luaL_error(s, "block outside grid");
      lua_pop(s, 1);
      lua_getfield(s, index, "type");
      const char *type = luaL_checkstring(s, -1);
      if (!strcmp(type, "table")) {
        lua_getfield(s, index, "columns");
        lua_getfield(s, index, "rows");
        const auto cols = lua_rawlen(s, -2), rows = lua_rawlen(s, -1);
        if (!cols || cols > 128 || !rows || rows > 128 || c.cells + cols * rows > 128)
          return luaL_error(s, "canvas cell limit");
        b.cols = cols;
        b.rows = rows;
        b.offset = c.cells;
        c.cells += cols * rows;
        lua_pop(s, 2);
      } else if (strcmp(type, "text")) return luaL_error(s, "invalid block type");
      lua_pop(s, 1);
      blockData(s, index, c, b);
      lua_pop(s, 1);
      ++c.count;
    }
  } else {
    if (!vm.canvas_ || vm.canvas_->page != page) return luaL_error(s, "unknown canvas");
    if (lua_gettop(s) == 1) {
      if (!vm.initializing_) return luaL_error(s, "show canvas at startup");
      vm.tiles_->show = page;
    } else {
      strcpy(vm.canvas_->title, tileText(s, 2, sizeof(vm.canvas_->title)));
      vm.canvas_->titleColor = rgb(s, 3);
    }
  }
  vm.tilesChanged_ = true;
  lua_pushboolean(s, true);
  return 1;
}

int Vm::canvasSet(lua_State *s) {
  auto &vm = self(s);
  auto *c = vm.canvas_;
  if (vm.evaluating_ || !c || c->page != luaL_checkinteger(s, 1)) return luaL_error(s, "unknown canvas");
  const auto *id = tileText(s, 2, sizeof(Block::id));
  for (unsigned i = 0; i < c->count; ++i) {
    if (strcmp(c->blocks[i].id, id)) continue;
    blockData(s, 3, *c, c->blocks[i]);
    vm.tilesChanged_ = true;
    lua_pushboolean(s, true);
    return 1;
  }
  return luaL_error(s, "unknown block");
}

int Vm::canvasEvent(lua_State *s) {
  auto &vm = self(s);
  const bool swipe = lua_toboolean(s, 3);
  if (!vm.initializing_ || !vm.canvas_ || vm.canvas_->page != luaL_checkinteger(s, 1) || vm.gestureRefs_[swipe])
    return luaL_error(s, "invalid gesture registration");
  luaL_checktype(s, 2, LUA_TFUNCTION);
  lua_pushvalue(s, 2);
  vm.gestureRefs_[swipe] = luaL_ref(s, LUA_REGISTRYINDEX);
  (swipe ? vm.canvas_->swipe : vm.canvas_->tap) = true;
  return 0;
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

bool Vm::dispatchTap(uint8_t index, Gesture gesture) {
  if (gesture.block) {
    if (!canvas_ || !gestureRefs_[gesture.direction != 0] || gesture.direction > 4 ||
        gesture.block > canvas_->count) return true;
    static const char *directions[] = {"", "left", "right", "up", "down"};
    lua_pushcfunction(state_, [](lua_State *s) -> int {
      auto &vm = self(s);
      const auto &event = *static_cast<const Gesture *>(lua_touserdata(s, 1));
      const auto &block = vm.canvas_->blocks[event.block - 1];
      lua_rawgeti(s, LUA_REGISTRYINDEX, vm.gestureRefs_[event.direction != 0]);
      lua_pushinteger(s, vm.canvas_->page);
      if (event.direction) {
        lua_pushstring(s, directions[event.direction]);
        lua_pushstring(s, block.id);
        lua_call(s, 3, 0);
      } else {
        lua_pushstring(s, block.id);
        lua_pushinteger(s, event.row);
        lua_pushboolean(s, event.hold);
        lua_pushinteger(s, event.col);
        lua_call(s, 5, 0);
      }
      return 0;
    });
    lua_pushlightuserdata(state_, &gesture);
    return capture(lua_pcall(state_, 1, 0, 0));
  }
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
