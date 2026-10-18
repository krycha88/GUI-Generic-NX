// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <Arduino.h>
#include <supla/element.h>
#include "device_types.h"
#if defined(ARDUINO_ARCH_ESP8266) && (defined(SUPLA_CSE7761) || defined(SUPLA_BL0939))
#include <SoftwareSerial.h>
#endif

namespace DeviceUtils {

// --- WiFi ---
void setupWiFiStability();

// --- Supla / Sensors ---
uint8_t getCountSensorChannels();
uint8_t getCountActiveThermostat();
uint8_t getCountChannels();
HardwareSerial &getHardwareSerial(int8_t rxPin, int8_t txPin = -1, unsigned long baud = 4800, uint32_t cfg = SERIAL_8N1);
HardwareSerial *requestHardwareSerial(ChannelType owner, int8_t rxPin,
                                     int8_t txPin, unsigned long baud,
                                     uint32_t cfg);
#if defined(ARDUINO_ARCH_ESP8266) && (defined(SUPLA_CSE7761) || defined(SUPLA_BL0939))
Stream *createSoftwareSerial(int8_t rxPin, int8_t txPin, unsigned long baud,
                             EspSoftwareSerial::Config cfg);
#endif

}  // namespace DeviceUtils
