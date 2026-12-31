// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stddef.h>
#include <stdint.h>

struct lua_State;
struct lua_Debug;

namespace NxLua {

#if defined(SUPLA_LUA) && defined(SUPLA_TFT_ILI9341) && defined(ARDUINO_ARCH_ESP32)
#define SUPLA_LUA_TFT
enum class TileStyle : uint8_t { Normal, Ok, Info, Warn, Alert, Offline };
enum class TileIcon : uint8_t { None, Temperature, Humidity, Light, Power };
enum class WeatherIcon : uint8_t { Sun, Partly, Cloud, Rain, Snow, Storm, Fog };
struct Weather {
  uint32_t updated;
  float temperature;
  float wind;
  uint8_t humidity;
  uint8_t page;
  WeatherIcon icon;
  char city[32];
  struct {
    char day[9];
    float temperature;
    WeatherIcon icon;
  } forecast[4];
};
struct TftTile {
  char id[16];
  char title[32];
  char value[32];
  char unit[12];
  uint8_t page;
  uint8_t slot;
  TileStyle style;
  TileIcon icon;
  bool tappable;
};
constexpr uint8_t MaxTftPages = 4;
struct TftPage {
  uint8_t number;
  char title[32];
};
struct Block {
  char id[16];
  uint8_t x, y, w, h, cols, rows, offset, lines;
  uint16_t bg, border;
  uint32_t revision;
  struct {
    char text[48];
    uint16_t color;
  } text[4];
};
struct Canvas {
  uint8_t page, grid, count, cells;
  bool swipe, tap;
  uint16_t bg, titleColor;
  char title[32];
  Block blocks[12];
  uint16_t colors[128];
};
struct Gesture {
  uint8_t block, col, row, direction;
  bool hold;
};
struct StoredNumber {
  uint8_t bytes[37];
  size_t size;
};
bool readCanvas(Canvas &out);
struct TftTiles {
  uint8_t show, canvasPage;
  uint32_t session;
  TftTile items[4];
  uint8_t count;
  TftPage pages[MaxTftPages];
  uint8_t pageCount;
  Weather weather;
};
uint32_t tftSession();
bool readTftTiles(TftTiles &out);
bool tapTftTile(uint32_t token, Gesture gesture = {});
#endif

#ifdef ARDUINO_ARCH_ESP32
constexpr size_t MaxResponse = 16 * 1024;
struct HttpRequest;
#endif

constexpr size_t MaxBindings = 16;
constexpr size_t MaxSubscriptions = 16;
static_assert(MaxBindings <= 16, "Binding dependencies must fit in 16 bits");
constexpr size_t MaxSamples = MaxBindings * 9;
constexpr size_t MaxActions = 4;
struct Limits {
  size_t sourceBytes;
  size_t vmBytes;
};
constexpr Limits InternalLimits{4096, 32 * 1024};
constexpr Limits ExternalLimits{8192, 48 * 1024};
#ifdef SUPLA_LUA_TFT
constexpr Limits CanvasLimits{16 * 1024, 160 * 1024};
#endif

enum class Field : uint8_t {
  State, Open,
#ifdef SUPLA_HVAC
  Heating,
#endif
#ifdef SUPLA_BUTTON
  Pressed,
#endif
  Temperature, Humidity, Value, Current, Power, Voltage
};
constexpr const char *FieldNames[] = {
  "state", "open",
#ifdef SUPLA_HVAC
  "heating",
#endif
#ifdef SUPLA_BUTTON
  "pressed",
#endif
  "temperature", "humidity", "value", "current", "power", "voltage"
};

constexpr bool isBooleanField(Field field) {
  return field < Field::Temperature;
}

#ifdef SUPLA_BUTTON
enum ButtonEvent : uint8_t { Click = 1, DoubleClick = 2, Hold = 4 };
uint8_t buttonEvent(const char *name);
#endif

struct Sample {
  uint32_t identity;
  uint8_t channel;
  Field field;
  uint8_t phase;
  bool valid;
  double value;
};

struct Action {
  uint32_t identity;
  uint32_t requestedAt;
  uint8_t channel;
  bool on;
};

struct PushNotification {
  uint32_t requestedAt;
  char title[101];
  char message[256];
};

using Clock = uint32_t (*)();
using Reallocate = void *(*)(void *, size_t);

struct Binding {
  char alias[24];
  uint32_t identity;
  uint8_t channel;
  bool output;
#ifdef SUPLA_BUTTON
  uint8_t buttonEvents;
#endif
};

struct Decision {
  char result[8];
  char reason[80];
  uint8_t channel;
};

class Vm {
 public:
  Vm(Clock clock, Reallocate reallocate, bool simulation = false,
     Clock budgetClock = nullptr, Limits limits = InternalLimits);
  ~Vm();
  Vm(const Vm &) = delete;
  Vm &operator=(const Vm &) = delete;

  bool load(const char *source, size_t length);
  bool step(const Sample *samples, size_t count);
#ifdef SUPLA_BUTTON
  bool dispatchButtons(const uint8_t *events);
#endif
  size_t takeActions(Action *out);
  void takeNotification(PushNotification &out);
  PushNotification *releaseNotification();
  size_t bindingCount() const { return bindingCount_; }
  const Binding *bindings() const { return bindings_; }
  size_t decisionCount() const { return protectionCount_; }
  const Decision *decisions() const { return decisions_; }
  const char *error() const { return error_; }
  const char *lastLog() const { return log_; }
  size_t peak() const { return peak_; }
#ifdef SUPLA_LUA_TFT
  const TftTiles *tftTiles() const { return tiles_; }
  bool dispatchTap(uint8_t index, Gesture gesture = {});
  const Canvas *canvas() const { return canvas_; }
  StoredNumber stored{};
  bool saveNumber = false;
  bool takeTftChange() {
    const bool changed = tilesChanged_;
    tilesChanged_ = false;
    return changed;
  }
#endif

 private:
  struct Callback {
    int ref;
    uint8_t binding;
    uint8_t event;
  };
  struct Timer {
    char id[16];
    int ref;
    uint32_t due;
  };
  struct Protection {
    int ref;
    uint8_t binding;
    uint16_t dependencies;
  };

  static Vm &self(lua_State *state);
  static void *allocate(void *user, void *ptr, size_t oldSize, size_t size);
  static void hook(lua_State *state, lua_Debug *);
  static int install(lua_State *state);
  static int bind(lua_State *state);
  static int protect(lua_State *state);
  static int get(lua_State *state);
  static int on(lua_State *state);
  static int onStart(lua_State *state);
  static int action(lua_State *state);
  static int notify(lua_State *state);
#ifdef SUPLA_LUA_TFT
  TftTiles &ensureTiles(lua_State *state);
  TftPage &ensurePage(lua_State *state, uint8_t number);
  static int tftPage(lua_State *state);
  static int tftWeather(lua_State *state);
  static int tftTile(lua_State *state);
  static int tftSet(lua_State *state);
  static int onTap(lua_State *state);
  static int canvasPage(lua_State *state);
  static int canvasSet(lua_State *state);
  static int canvasEvent(lua_State *state);
  static int storage(lua_State *state);
  static int ticks(lua_State *state);
  static int installCanvas(lua_State *state);
  Canvas *canvas_ = nullptr;
  int gestureRefs_[2]{};
  int tapRefs_[4]{};
  TftTiles *tiles_ = nullptr;
  bool tilesChanged_ = false;
#endif
#ifdef ARDUINO_ARCH_ESP32
  static int http(lua_State *state);
  static int deliverHttp(lua_State *state);
  bool pollHttp();
  void releaseHttp();
  HttpRequest *request_ = nullptr;
  int httpRef_ = 0;
#endif
  static int after(lua_State *state);
  static int cancel(lua_State *state);
  static int log(lua_State *state);
  static uint32_t identity(lua_State *state, int index);
  static uint8_t channel(lua_State *state, int index);
  static const char *timerId(lua_State *state);
  static uint8_t bindingIndex(lua_State *state, int index);
  void startBudget();
  bool call(int ref);
  bool evaluate(const Protection &protection, Decision &decision);
  bool capture(int status);

  Clock clock_;
  Clock budgetClock_;
  Reallocate reallocate_;
  bool simulation_;
  Limits limits_;
  lua_State *state_ = nullptr;
  size_t used_ = 0;
  size_t peak_ = 0;
  uint32_t began_ = 0;
  unsigned instructions_ = 0;
  bool initializing_ = true;
  bool evaluating_ = false;
  uint16_t dependencies_ = 0;
  Binding bindings_[MaxBindings]{};
  size_t bindingCount_ = 0;
  Protection protection_[4]{};
  Decision decisions_[4]{};
  size_t protectionCount_ = 0;
  int startRef_ = 0;
  Callback callbacks_[MaxSubscriptions]{};
  size_t callbackCount_ = 0;
  Timer timers_[2]{};
  Sample samples_[MaxSamples]{};
  size_t sampleCount_ = 0;
  Action actions_[MaxActions]{};
  size_t actionCount_ = 0;
  PushNotification *notification_ = nullptr;
  char error_[128]{};
  char log_[96]{};
};

}  // namespace NxLua
