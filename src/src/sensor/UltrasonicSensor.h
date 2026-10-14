#pragma once

#ifdef SUPLA_ULTRASONIC

#include <Arduino.h>
#include <supla/sensor/general_purpose_measurement.h>
#ifdef ARDUINO_ARCH_ESP32
#include <driver/gpio.h>
#endif
#include <math.h>
#include <stddef.h>
#include "../device/device_types.h"
#include "../network/custom_html_element.h"

namespace Ultrasonic {

struct __attribute__((packed)) Settings {
  uint8_t model = 0;
  uint8_t mode = 0;
  uint16_t minDistance = 200;
  uint16_t maxDistance = 40000;
  uint16_t intervalMs = 1000;
  uint16_t tankEmpty = 40000;
  uint16_t tankFull = 200;
};

static_assert(sizeof(Settings) == 12, "Invalid ultrasonic settings size");

inline size_t settingsSize(const Settings &s) {
  return s.mode ? sizeof(Settings) : offsetof(Settings, tankEmpty);
}

inline bool validSettings(const Settings &s) {
  const uint16_t lower = s.model == 1 ? 2000 : 200;
  const uint16_t upper = s.model == 1 ? 60000 : 40000;
  return s.model <= 1 && s.mode <= 1 && s.intervalMs > 0 &&
         s.minDistance >= 200 && s.minDistance < s.maxDistance && s.maxDistance >= lower &&
         s.maxDistance <= upper && (!s.mode ||
         (s.tankEmpty > s.tankFull && s.tankFull >= s.minDistance && s.tankFull >= lower &&
          s.tankEmpty <= s.maxDistance));
}

enum class Status : uint8_t { Warming, Valid, NoEcho, Timeout, OutOfRange, InvalidConfig };

constexpr const char *configKey = "us_v4";
void load();
const Settings &getSettings();
const ChannelConfig *getGpioConfig(int8_t &echoPin);
bool isConfigured();
bool validPin(int pin, bool output);
bool pinsAvailable(int8_t trigPin, int8_t echoPin);
bool save(Settings settings, bool enabled);
void begin();


}

namespace Supla {
namespace Sensor {

class UltrasonicSensor : public GeneralPurposeMeasurement {
 public:
  UltrasonicSensor(const Ultrasonic::Settings &settings, const ChannelConfig &trigger, int8_t echoPin)
      : GeneralPurposeMeasurement(nullptr, false), settings(settings),
        trigPin(trigger.gpio), echoPin(echoPin) {
    setDefaultUnitAfterValue(settings.mode ? "%" : "cm");
    setDefaultValuePrecision(2);
    setDefaultRefreshIntervalMs(settings.intervalMs);
    getChannel()->setInitialCaption(settings.mode ? "Tank Level" : "Ultrasonic Distance");
    getChannel()->setChannelNumber(trigger.suplaChannelNumber);
  }

  ~UltrasonicSensor() override {
    if (initialized) {
      detachInterrupt(digitalPinToInterrupt(echoPin));
      digitalWrite(trigPin, LOW);
    }
  }

  void onInit() override {
    if (Ultrasonic::validSettings(settings) && Ultrasonic::pinsAvailable(trigPin, echoPin)) {
      pinMode(trigPin, OUTPUT);
      digitalWrite(trigPin, LOW);
      pinMode(echoPin, INPUT);
      attachInterruptArg(digitalPinToInterrupt(echoPin), onEcho, this, CHANGE);
      lastStart = millis();
      initialized = true;
    } else {
      failed(Ultrasonic::Status::InvalidConfig);
    }
    GeneralPurposeMeasurement::onInit();
  }

  double getValue() override {
    if (status != Ultrasonic::Status::Valid) return NAN;
    if (!settings.mode) return lastDistance;
    const double percent = 100.0 * (settings.tankEmpty - lastDistance * 100.0) /
                           (settings.tankEmpty - settings.tankFull);
    if (percent < 0.0) return 0.0;
    if (percent > 100.0) return 100.0;
    return percent;
  }

  void iterateAlways() override {
    if (!initialized) return;
    const uint32_t nowMs = millis();
    const uint32_t nowUs = micros();
    if (state == State::Idle) {
      const uint32_t interval = settings.intervalMs < 60 ? 60 : settings.intervalMs;
      if (nowMs - lastStart >= interval) {
        lastStart = nowMs;
        if (digitalRead(echoPin) != LOW) {
          failed(Ultrasonic::Status::Timeout);
        } else {
          digitalWrite(trigPin, HIGH);
          triggerTime = micros();
          state = State::Trigger;
        }
      }
    } else if (state == State::Trigger) {
      if (nowUs - triggerTime >= 10) {
        lock();
        capture = Capture::Rise;
        echoStart = echoWidth = echoEnd = 0;
        triggerTime = micros();
        digitalWrite(trigPin, LOW);
        unlock();
        state = State::Echo;
      }
    } else {
      lock();
      const Capture captured = capture;
      const uint32_t width = echoWidth;
      const uint32_t end = echoEnd;
      const bool expired = nowUs - triggerTime >= timeoutUs;
      if (captured == Capture::Done || expired) capture = Capture::Idle;
      unlock();
      if (captured == Capture::Done) {
        state = State::Idle;
        if (end - triggerTime > timeoutUs) {
          failed(Ultrasonic::Status::Timeout);
        } else if (accept(width)) {
          publishPending = true;
        }
      } else if (expired) {
        state = State::Idle;
        failed(captured == Capture::Rise ? Ultrasonic::Status::NoEcho : Ultrasonic::Status::Timeout);
      }
    }
    if (publishPending && nowMs - lastReadTime > refreshIntervalMs) {
      GeneralPurposeMeasurement::iterateAlways();
      publishPending = false;
    }
  }

  Ultrasonic::Status getStatus() const { return status; }
  float lastValidDistance() const { return lastDistance; }
  bool isFresh() const { return status == Ultrasonic::Status::Valid; }

 private:
  enum class State : uint8_t { Idle, Trigger, Echo };
  enum class Capture : uint8_t { Idle, Rise, Fall, Done };
  static constexpr uint32_t timeoutUs = 40000;

  static void IRAM_ATTR onEcho(void *arg) {
    auto *sensor = static_cast<UltrasonicSensor *>(arg);
#ifdef ARDUINO_ARCH_ESP32
    portENTER_CRITICAL_ISR(&sensor->mux);
    const bool high = gpio_get_level(static_cast<gpio_num_t>(sensor->echoPin));
#else
    const bool high = digitalRead(sensor->echoPin);
#endif
    const uint32_t now = micros();
    if (sensor->capture == Capture::Rise && high) {
      sensor->echoStart = now;
      sensor->capture = Capture::Fall;
    } else if (sensor->capture == Capture::Fall && !high) {
      sensor->echoWidth = now - sensor->echoStart;
      sensor->echoEnd = now;
      sensor->capture = Capture::Done;
    }
#ifdef ARDUINO_ARCH_ESP32
    portEXIT_CRITICAL_ISR(&sensor->mux);
#endif
  }

  void lock() {
#ifdef ARDUINO_ARCH_ESP32
    portENTER_CRITICAL(&mux);
#else
    noInterrupts();
#endif
  }

  void unlock() {
#ifdef ARDUINO_ARCH_ESP32
    portEXIT_CRITICAL(&mux);
#else
    interrupts();
#endif
  }

  bool accept(uint32_t pulseUs) {
    const uint32_t lower = settings.model == 1 ? 2000U : 200U;
    const uint32_t minimum = settings.minDistance > lower ? settings.minDistance : lower;
    if (!pulseUs || pulseUs > timeoutUs || pulseUs * 100U < minimum * 58U ||
        pulseUs * 100U > uint32_t(settings.maxDistance) * 58U) {
      failed(Ultrasonic::Status::OutOfRange);
      return false;
    }
    samples[index] = static_cast<uint16_t>(pulseUs);
    index = (index + 1) % 5;
    if (count < 5) ++count;
    if (count < 5) {
      status = Ultrasonic::Status::Warming;
      return false;
    }
    uint16_t sorted[5];
    for (uint8_t i = 0; i < 5; ++i) sorted[i] = samples[i];
    for (uint8_t i = 1; i < 5; ++i) {
      for (uint8_t j = i; j > 0 && sorted[j] < sorted[j - 1]; --j) {
        const uint16_t value = sorted[j];
        sorted[j] = sorted[j - 1];
        sorted[j - 1] = value;
      }
    }
    lastDistance = sorted[2] / 58.0f;
    status = Ultrasonic::Status::Valid;
    return true;
  }

  void failed(Ultrasonic::Status error) {
    status = error;
    count = index = 0;
    publishPending = false;
    channel.setNewValue(NAN);
  }

  const Ultrasonic::Settings settings;
  const int8_t trigPin;
  const int8_t echoPin;
  uint16_t samples[5] = {};
  float lastDistance = NAN;
  uint8_t count = 0;
  uint8_t index = 0;
  Ultrasonic::Status status = Ultrasonic::Status::Warming;
  State state = State::Idle;
  volatile Capture capture = Capture::Idle;
  volatile uint32_t echoStart = 0;
  volatile uint32_t echoWidth = 0;
  volatile uint32_t echoEnd = 0;
  uint32_t triggerTime = 0;
  uint32_t lastStart = 0;
  bool initialized = false;
  bool publishPending = false;
#ifdef ARDUINO_ARCH_ESP32
  portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
#endif
};

}
}

namespace Supla {
namespace Html {

class UltrasonicParameter : public Supla::CustomHtmlElement {
 public:
  UltrasonicParameter();
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
  Ultrasonic::Settings pending;
  uint16_t fields = 0;
  bool enabled = false;
  bool invalid = false;
};

}
}

#endif
