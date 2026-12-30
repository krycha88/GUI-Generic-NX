// SPDX-FileCopyrightText: 2026 OpenAI
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include "../device/device_types.h"

#ifdef SUPLA_ADC_INPUT
namespace Adc {
bool validPin(int pin);
bool validAssignment(ChannelType type, int pin);
#ifdef SUPLA_NTC10K
constexpr uint8_t ntcGroups = 8;
#endif
}
#endif

#ifdef SUPLA_ADC
#include <Arduino.h>
#include <supla/sensor/general_purpose_measurement.h>
#include "../device/device_config.h"
#include "../network/custom_html_element.h"

namespace Adc {
constexpr uint8_t maxInputs = MAX_CHANNELS < BASE_RGBW - BASE_KPOP ? MAX_CHANNELS : BASE_RGBW - BASE_KPOP;
struct Settings {
  uint16_t adc1 = 0;
  uint16_t adc2 = 1;
  float value1 = 0;
  float value2 = 1;
  uint32_t interval = 1000;
  uint8_t samples = 8;
  uint8_t clamp = 0;
};
bool validSettings(const Settings &s);
double calibrate(double raw, const Settings &s);
bool syncAndSave();
void clear();
void begin(const ChannelConfig &channel);
void send(Supla::WebSender *sender);
bool sendReading(Supla::WebSender *sender, uint8_t channel);
bool handle(const char *key, const char *value);
void finish();
void exportJson(Supla::WebSender *sender);
bool importJson(const char *board, bool apply);
bool readJson(const char *&cursor, bool apply, const char *board = nullptr);
class Parameter : public Supla::CustomHtmlElement {
 public:
  Parameter();
  void send(Supla::WebSender *) override {}
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override { return handle(key, value); }
  void onProcessingEnd() override { finish(); }
};
}
#endif
