#pragma once
#include <Arduino.h>
#include <supla/element.h>

namespace DeviceUtils {

// --- WiFi ---
void setupWiFiStability();

// --- Supla / Sensors ---
uint8_t getCountSensorChannels();
uint8_t getCountActiveThermostat();
uint8_t getCountChannels();

}  // namespace DeviceUtils