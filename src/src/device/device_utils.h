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
HardwareSerial &getHardwareSerial(int8_t rxPin, int8_t txPin = -1, unsigned long baud = 4800, uint32_t cfg = SERIAL_8N1);

}  // namespace DeviceUtils