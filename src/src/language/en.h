// SPDX-FileCopyrightText: 2026 Goral64
// SPDX-License-Identifier: GPL-3.0-or-later

// English texts of the web UI and the fallback for other languages:
// language.h includes this file after the selected translation, so
// a text missing there is taken from here.
// Rules for all languages:
// - keep printf specifiers (%d, %s, %%) in the same order,
// - no ASCII apostrophe (texts are used in HTML attributes and JS
//   strings); use ’ instead.
// On ESP8266 plain string literals stay in RAM, so pass texts as PSTR()
// to Supla::sendFlash, flashText, labelForP, labeledFieldP or
// selectOptionP (network/flash_web.h).

#pragma once

#ifndef S_DS_PAIR
#define S_DS_PAIR "Pair a new sensor"
#define S_DS_SETUP "Assign DS18x20 to a GPIO, save and restart to enable pairing."
#define S_DS_SEARCHING "Searching for a new DS18B20 sensor…"
#define S_DS_NO_NEW "No new sensor found."
#define S_DS_FULL "Could not add the sensor. Check the available channels and the limit of 10 sensors per bus."
#define S_DS_PAIRED "Sensor paired."
#define S_DS_EMPTY "No paired sensors."
#define S_DS_REMOVE_CLOUD "To remove a sensor, delete its channel in SUPLA Cloud."
#endif

#ifndef S_SUPPORT_TITLE
#define S_SUPPORT_TITLE "Enjoying GUI-Generic NX?"
#endif
#ifndef S_SUPPORT_FUNDING
#define S_SUPPORT_FUNDING "Your support helps me develop the project. Thanks!"
#endif
#ifndef S_SUPPORT_BUTTON
#define S_SUPPORT_BUTTON "Buy me a coffee"
#endif
#ifndef S_SUPPORT_PAYPAL
#define S_SUPPORT_PAYPAL "PayPal"
#endif

#ifndef S_GPIO_PARAMETERS
#define S_GPIO_PARAMETERS "Parameters"
#endif
#ifndef S_FN_ROLLER_BUTTON_UP
#define S_FN_ROLLER_BUTTON_UP "Roller shutter button — up"
#endif
#ifndef S_FN_ROLLER_BUTTON_DOWN
#define S_FN_ROLLER_BUTTON_DOWN "Roller shutter button — down"
#endif

// Common
#ifndef S_SAVE
#define S_SAVE "Save"
#endif
#ifndef S_SAVE_BUTTON
#define S_SAVE_BUTTON "SAVE"
#endif
#ifndef S_HOME
#define S_HOME "HOME"
#endif
#ifndef S_LOADING
#define S_LOADING "Loading..."
#endif
#ifndef S_PASSWORD
#define S_PASSWORD "Password"
#endif
#ifndef S_RESTART
#define S_RESTART "Restart"
#endif
#ifndef S_LOGOUT
#define S_LOGOUT "Logout"
#endif
#ifndef S_ENABLED_CAPS
#define S_ENABLED_CAPS "ENABLED"
#endif
#ifndef S_DISABLED_CAPS
#define S_DISABLED_CAPS "DISABLED"
#endif

// Page header and notices
#ifndef S_DATA_SAVED
#define S_DATA_SAVED "Data saved"
#endif
#ifndef S_LAST_STATE
#define S_LAST_STATE "LAST STATE"
#endif
#ifndef S_FIRMWARE
#define S_FIRMWARE "Firmware"
#endif
#ifndef S_UPTIME
#define S_UPTIME "Uptime"
#endif
#ifndef S_EEPROM_WRITE_COUNT
#define S_EEPROM_WRITE_COUNT "EEPROM writes since restart"
#endif
#ifndef S_FREE_MEMORY
#define S_FREE_MEMORY "Free Memory"
#endif
#ifndef S_LARGEST_FREE_BLOCK
#define S_LARGEST_FREE_BLOCK "Largest Free Block"
#endif
#ifndef S_HEAP_FRAGMENTATION
#define S_HEAP_FRAGMENTATION "Heap Fragmentation"
#endif
#ifndef S_BYTES
#define S_BYTES "bytes"
#endif
#ifndef S_RESTART_REQUIRED
#define S_RESTART_REQUIRED "Settings saved. Restart required to apply all changes."
#endif
#ifndef S_RESTART_NOW
#define S_RESTART_NOW "Restart now"
#endif
#ifndef S_RESTARTING
#define S_RESTARTING "Restarting..."
#endif
#ifndef S_RETRY_RESTART
#define S_RETRY_RESTART "Retry restart"
#endif
#ifndef S_TOOLS_BUTTON
#define S_TOOLS_BUTTON "TOOLS"
#endif

// Main menu
#ifndef S_MENU_CONFIGURATION
#define S_MENU_CONFIGURATION "Configuration"
#endif
#ifndef S_MENU_CONNECTIVITY
#define S_MENU_CONNECTIVITY "Connectivity"
#endif
#ifndef S_MENU_HARDWARE
#define S_MENU_HARDWARE "Hardware"
#endif
#ifndef S_MENU_INTEGRATIONS
#define S_MENU_INTEGRATIONS "Integrations"
#endif
#ifndef S_MENU_SYSTEM
#define S_MENU_SYSTEM "System"
#endif
#ifndef S_WIFI_SETTINGS
#define S_WIFI_SETTINGS "Wi-Fi Settings"
#endif
#ifndef S_SUPLA_SETTINGS
#define S_SUPLA_SETTINGS "Supla Settings"
#endif
#ifndef S_ETHERNET_SETTINGS
#define S_ETHERNET_SETTINGS "Ethernet Settings"
#endif
#ifndef S_GPIO_FUNCTIONS
#define S_GPIO_FUNCTIONS "GPIO Functions"
#endif
#ifndef S_IO_PARAMETERS
#define S_IO_PARAMETERS "I/O Parameters"
#endif
#ifndef S_ADDITIONAL
#define S_ADDITIONAL "Additional"
#endif
#ifndef S_ADDITIONAL_SETTINGS
#define S_ADDITIONAL_SETTINGS "Additional Settings"
#endif
#ifndef S_I2C_SENSORS
#define S_I2C_SENSORS "I2C Sensors"
#endif
#ifndef S_CALC_TITLE
#define S_CALC_TITLE "Thermal comfort"
#endif
#ifndef S_CALC_MENU
#define S_CALC_MENU "Dew point and heat"
#endif
#ifndef S_CALC_SET
#define S_CALC_SET "Set"
#endif
#ifndef S_CALC_DESCRIPTION
#define S_CALC_DESCRIPTION "Calculations use existing sensors and require no additional hardware. Sending to SUPLA creates additional channels."
#endif
#ifndef S_CALC_TEMPERATURE
#define S_CALC_TEMPERATURE "Temperature source"
#endif
#ifndef S_CALC_HUMIDITY
#define S_CALC_HUMIDITY "Humidity source"
#endif
#ifndef S_CALC_DEW
#define S_CALC_DEW "Dew point"
#endif
#ifndef S_CALC_HEAT
#define S_CALC_HEAT "Heat index"
#endif
#ifndef S_CALC_ERROR
#define S_CALC_ERROR "Invalid settings or no free channel."
#endif
#ifndef S_CALC_SAVED
#define S_CALC_SAVED "Calculated values saved."
#endif
#ifndef S_ULTRASONIC
#define S_ULTRASONIC "Ultrasonic"
#endif
#ifndef S_IO_EXPANDERS
#define S_IO_EXPANDERS "I/O Expanders"
#endif
#ifndef S_CALIBRATE_ENERGY
#define S_CALIBRATE_ENERGY "Calibrate Energy"
#endif
#ifndef S_DIRECT_LINKS
#define S_DIRECT_LINKS "Direct Links"
#endif
#ifndef S_TOOLS
#define S_TOOLS "Tools"
#endif
#ifndef S_CHANGE_PASSWORD
#define S_CHANGE_PASSWORD "Change Password"
#endif

// Channel readings on the home page
#ifndef S_CHANNEL_FMT
#define S_CHANNEL_FMT "Channel #%d"
#endif
#ifndef S_READINGS_UNAVAILABLE
#define S_READINGS_UNAVAILABLE "Readings unavailable"
#endif
#ifndef S_VALUE_UNAVAILABLE
#define S_VALUE_UNAVAILABLE "unavailable"
#endif
#ifndef S_UNAVAILABLE
#define S_UNAVAILABLE "Unavailable"
#endif
#ifndef S_FREQUENCY
#define S_FREQUENCY "Frequency"
#endif
#ifndef S_PHASE_FMT
#define S_PHASE_FMT "Phase L%d"
#endif
#ifndef S_VOLTAGE
#define S_VOLTAGE "Voltage"
#endif
#ifndef S_CURRENT
#define S_CURRENT "Current"
#endif
#ifndef S_ACTIVE_POWER
#define S_ACTIVE_POWER "Active power"
#endif
#ifndef S_REACTIVE_POWER
#define S_REACTIVE_POWER "Reactive power"
#endif
#ifndef S_APPARENT_POWER
#define S_APPARENT_POWER "Apparent power"
#endif
#ifndef S_POWER_FACTOR
#define S_POWER_FACTOR "Power factor"
#endif
#ifndef S_PHASE_ANGLE
#define S_PHASE_ANGLE "Phase angle"
#endif
#ifndef S_IMPORTED_ENERGY
#define S_IMPORTED_ENERGY "Imported energy"
#endif
#ifndef S_EXPORTED_ENERGY
#define S_EXPORTED_ENERGY "Exported energy"
#endif
#ifndef S_IMPORTED_REACTIVE_ENERGY
#define S_IMPORTED_REACTIVE_ENERGY "Imported reactive energy"
#endif
#ifndef S_EXPORTED_REACTIVE_ENERGY
#define S_EXPORTED_REACTIVE_ENERGY "Exported reactive energy"
#endif
#ifndef S_BALANCED_IMPORTED_ENERGY
#define S_BALANCED_IMPORTED_ENERGY "Balanced imported energy"
#endif
#ifndef S_BALANCED_EXPORTED_ENERGY
#define S_BALANCED_EXPORTED_ENERGY "Balanced exported energy"
#endif
#ifndef S_VOLTAGE_ANGLE
#define S_VOLTAGE_ANGLE "Voltage angle"
#endif
#ifndef S_VOLTAGE_SEQUENCE
#define S_VOLTAGE_SEQUENCE "Voltage sequence"
#endif
#ifndef S_CURRENT_SEQUENCE
#define S_CURRENT_SEQUENCE "Current sequence"
#endif
#ifndef S_CALIBRATING
#define S_CALIBRATING "Calibrating"
#endif
#ifndef S_CLOSED
#define S_CLOSED "Closed"
#endif
#ifndef S_TILT
#define S_TILT "Tilt"
#endif
#ifndef S_TEMPERATURE
#define S_TEMPERATURE "Temperature"
#endif
#ifndef S_HUMIDITY
#define S_HUMIDITY "Humidity"
#endif
#ifndef S_PRESSURE
#define S_PRESSURE "Pressure"
#endif
#ifndef S_VALUE
#define S_VALUE "Value"
#endif
#ifndef S_SENSOR_ACTIVE
#define S_SENSOR_ACTIVE "Sensor: active"
#endif
#ifndef S_SENSOR_INACTIVE
#define S_SENSOR_INACTIVE "Sensor: inactive"
#endif
#ifndef S_RELAY_ON
#define S_RELAY_ON "Relay: ON"
#endif
#ifndef S_RELAY_OFF
#define S_RELAY_OFF "Relay: OFF"
#endif
#ifndef S_BRIGHTNESS
#define S_BRIGHTNESS "Brightness"
#endif
#ifndef S_COLOR_BRIGHTNESS
#define S_COLOR_BRIGHTNESS "Color brightness"
#endif
#ifndef S_TAB_LIGHTING
#define S_TAB_LIGHTING "Lighting"
#endif
#ifndef S_SHARED_PWM
#define S_SHARED_PWM "Shared PWM settings"
#endif
#ifndef S_PWM_FREQUENCY_HZ
#define S_PWM_FREQUENCY_HZ "PWM frequency (Hz)"
#endif
#ifndef S_WHITE_BRIGHTNESS_MIN
#define S_WHITE_BRIGHTNESS_MIN "Minimum white brightness (%)"
#define S_WHITE_BRIGHTNESS_MAX "Maximum white brightness (%)"
#define S_COLOR_BRIGHTNESS_MIN "Minimum color brightness (%)"
#define S_COLOR_BRIGHTNESS_MAX "Maximum color brightness (%)"
#endif
#ifndef S_SHARED_DIMMING
#define S_SHARED_DIMMING "Shared dimming settings"
#define S_DIMMING_HOLD_REPEAT "Hold repeat interval (10–250 ms)"
#define S_DIMMING_BUTTON_STEP "Button brightness step (percentage points, max 100)"
#define S_DIMMING_FADE "Fade duration (ms, max 65535)"
#define S_DIMMING_LIMIT_PAUSE "Pause at minimum and maximum brightness (ms, max 65535)"
#endif
#ifndef S_LIGHTING_INVALID
#define S_LIGHTING_INVALID "Invalid lighting settings"
#endif
#ifndef S_LIGHTING_READ_ERROR
#define S_LIGHTING_READ_ERROR "Could not read lighting settings."
#endif
#ifndef S_WHITE_TEMPERATURE_RAW
#define S_WHITE_TEMPERATURE_RAW "White temperature (raw)"
#endif
#ifndef S_OUTPUT
#define S_OUTPUT "Output"
#endif
#ifndef S_OUTPUT_ON
#define S_OUTPUT_ON "Output: ON"
#endif
#ifndef S_OUTPUT_OFF
#define S_OUTPUT_OFF "Output: OFF"
#endif
#ifndef S_HEATING_SETPOINT
#define S_HEATING_SETPOINT "Heating setpoint"
#endif
#ifndef S_COOLING_SETPOINT
#define S_COOLING_SETPOINT "Cooling setpoint"
#endif
#ifndef S_THERMOMETER_ERROR
#define S_THERMOMETER_ERROR "Thermometer error"
#endif
#ifndef S_ACTION_TRIGGER_NO_READING
#define S_ACTION_TRIGGER_NO_READING "Action trigger (no continuous reading)"
#endif
#ifndef S_UNSUPPORTED_CHANNEL_TYPE
#define S_UNSUPPORTED_CHANNEL_TYPE "Unsupported channel type"
#endif

// HVAC page
#ifndef S_THERMOSTAT_FMT
#define S_THERMOSTAT_FMT "Thermostat #%d"
#endif
#ifndef S_NO_THERMOSTAT_SELECTED
#define S_NO_THERMOSTAT_SELECTED "No thermostat selected."
#endif

// GPIO functions
#ifndef S_DEVICE_NAME
#define S_DEVICE_NAME "Device name"
#endif
#ifndef S_FN_NONE
#define S_FN_NONE "None"
#endif
#ifndef S_FN_RELAY
#define S_FN_RELAY "Relay"
#endif
#ifndef S_FN_BUTTON
#define S_FN_BUTTON "Button"
#endif
#ifndef S_FN_BUTTON_LADDER
#define S_FN_BUTTON_LADDER "Button, resistor ladder"
#endif
#ifndef S_FN_STATUS_LED
#define S_FN_STATUS_LED "Status LED"
#endif
#ifndef S_FN_HVAC_OUTPUT
#define S_FN_HVAC_OUTPUT "HVAC thermostat output"
#endif
#ifndef S_FN_RED
#define S_FN_RED "Red"
#endif
#ifndef S_FN_GREEN
#define S_FN_GREEN "Green"
#endif
#ifndef S_FN_BLUE
#define S_FN_BLUE "Blue"
#endif
#ifndef S_FN_WARM_WHITE
#define S_FN_WARM_WHITE "Warm white"
#endif
#ifndef S_FN_COLD_WHITE
#define S_FN_COLD_WHITE "Cold white"
#endif
#ifndef S_FN_SHUTTER_UP
#define S_FN_SHUTTER_UP "Roller shutter motor up"
#endif
#ifndef S_FN_SHUTTER_DOWN
#define S_FN_SHUTTER_DOWN "Roller shutter motor down"
#endif
#ifndef S_FN_BINARY_SENSOR
#define S_FN_BINARY_SENSOR "Binary sensor"
#endif
#ifndef S_FN_IMPULSE_COUNTER
#define S_FN_IMPULSE_COUNTER "Impulse counter"
#endif
#ifndef S_FN_ADC_PIN
#define S_FN_ADC_PIN "ADC Pin"
#endif
#ifndef S_FN_ULTRASONIC_TRIG
#define S_FN_ULTRASONIC_TRIG "Ultrasonic TRIG"
#endif
#ifndef S_FN_ULTRASONIC_ECHO
#define S_FN_ULTRASONIC_ECHO "Ultrasonic ECHO"
#endif
#ifndef S_FN_CSE7761_RX
#define S_FN_CSE7761_RX "CSE7761 RX (A/B meters)"
#endif
#ifndef S_FN_BL0939_RX
#define S_FN_BL0939_RX "BL0939 RX (meters A/B)"
#endif
#ifndef S_PZEM_3F_HINT
#define S_PZEM_3F_HINT "PZEM 3F: set the three meter addresses to 0x01, 0x02 and 0x03 before connecting them to one RX/TX pair. Select both PZEM pins in the same mode. Tasmota template import selects 1F by default."
#endif
#ifndef S_LAN_PIN
#define S_LAN_PIN "LAN pin"
#endif
#ifndef S_LAN_PIN_CONFLICT
#define S_LAN_PIN_CONFLICT "Conflict: saved function uses this LAN pin."
#endif
#ifndef S_ERR_GPIO_RESERVED_LAN
#define S_ERR_GPIO_RESERVED_LAN "GPIO reserved for LAN"
#endif
#ifndef S_ERR_I2C_GROUP
#define S_ERR_I2C_GROUP "I2C group must be 1 or 2"
#endif
#ifndef S_ERR_NO_FREE_CHANNEL
#define S_ERR_NO_FREE_CHANNEL "No free SUPLA channel"
#endif
#ifndef S_ERR_INVALID_TFT_GPIO
#define S_ERR_INVALID_TFT_GPIO "Invalid TFT/SPI GPIO"
#endif
#ifndef S_ERR_TFT_ASSIGNED
#define S_ERR_TFT_ASSIGNED "TFT/SPI function is already assigned to another GPIO"
#endif
#ifndef S_ERR_GPIO_IN_USE
#define S_ERR_GPIO_IN_USE "GPIO is already assigned to another function"
#endif
#ifndef S_ERR_ADC_PIN
#define S_ERR_ADC_PIN "ADC Pin requires an ADC input (ADC1 on ESP32)"
#endif
#ifndef S_ERR_INVALID_ULTRASONIC_GPIO
#define S_ERR_INVALID_ULTRASONIC_GPIO "Invalid ultrasonic GPIO"
#endif
#ifndef S_ERR_ACS758_ADC
#define S_ERR_ACS758_ADC "ACS758 requires an ADC pin (ADC1 on ESP32)"
#endif

// I/O and button parameters
#ifndef S_PARAMETERS_FMT
#define S_PARAMETERS_FMT "%s Parameters"
#endif
#ifndef S_ROLLER_SHUTTER_UP
#define S_ROLLER_SHUTTER_UP "Roller shutter UP"
#endif
#ifndef S_ROLLER_SHUTTER_DOWN
#define S_ROLLER_SHUTTER_DOWN "Roller shutter DOWN"
#endif
#ifndef S_ACTIVE_STATE
#define S_ACTIVE_STATE "Active state"
#endif
#ifndef S_ACTIVE_LOW
#define S_ACTIVE_LOW "Active LOW"
#endif
#ifndef S_ACTIVE_HIGH
#define S_ACTIVE_HIGH "Active HIGH"
#endif
#ifndef S_INTERNAL_PULLUP
#define S_INTERNAL_PULLUP "Internal pull-up"
#endif
#ifndef S_ENABLED
#define S_ENABLED "Enabled"
#endif
#ifndef S_DISABLED
#define S_DISABLED "Disabled"
#endif
#ifndef S_BUTTON_PARAMETERS
#define S_BUTTON_PARAMETERS "Button Parameters"
#endif
#ifndef S_TYPE
#define S_TYPE "Type"
#endif
#ifndef S_MONOSTABLE
#define S_MONOSTABLE "Monostable"
#endif
#ifndef S_BISTABLE
#define S_BISTABLE "Bistable"
#endif
#ifndef S_MOTION_SENSOR
#define S_MOTION_SENSOR "Motion sensor"
#endif
#ifndef S_FUNCTION
#define S_FUNCTION "Function"
#endif
#ifndef S_LIGHTING_GROUP_ACTIONS
#define S_LIGHTING_GROUP_ACTIONS "Lighting group actions"
#endif
#ifndef S_BUTTON_STAIRCASE
#define S_BUTTON_STAIRCASE "Staircase timer (hold for 2 s to keep the light on)"
#endif
#ifndef S_RF_BUTTONS
#define S_RF_BUTTONS "433 MHz RF buttons"
#define S_RF_ADD "Add RF button"
#define S_RF_FIRST "Press the remote button."
#define S_RF_SECOND "Release the button, wait a moment and press it again."
#define S_RF_NO_CODE "No code was received."
#define S_RF_NO_SECOND "No second press was received."
#define S_RF_DIFFERENT "Two different codes were received. Try again with the same button."
#define S_RF_DUPLICATE "An RF button already uses this code."
#define S_RF_READY "Code confirmed. Enter a name, optionally select a local target, and save."
#define S_RF_NAME "RF button name"
#define S_RF_TARGET_UNAVAILABLE "Local target unavailable"
#define S_RF_DELETE "Delete RF button"
#define S_RF_FULL "RF button limit reached. Delete an entry and save."
#define S_RF_INVALID_NAME "Enter an RF button name (1 to 24 UTF-8 bytes)."
#define S_RF_SAVE_ERROR "Could not save RF buttons."
#ifdef ARDUINO_ARCH_ESP8266
#define S_RF_GPIO_CONFIG "Select one RF DATA pin or an RF Sonoff RX/TX pair."
#else
#define S_RF_GPIO_CONFIG "Select one RF DATA pin."
#endif
#endif
#ifndef S_BUTTON_ROLLER_UP
#define S_BUTTON_ROLLER_UP "Roller shutter: Up"
#endif
#ifndef S_BUTTON_ROLLER_DOWN
#define S_BUTTON_ROLLER_DOWN "Roller shutter: Down"
#endif
#ifndef S_ROLLER_BUTTONS
#define S_ROLLER_BUTTONS "Roller shutter control"
#endif
#ifndef S_ROLLER_BUTTON_MODE
#define S_ROLLER_BUTTON_MODE "Up/down button operation"
#endif
#ifndef S_ROLLER_BUTTON_AUTO
#define S_ROLLER_BUTTON_AUTO "Press and release — automatic movement"
#endif
#ifndef S_ROLLER_BUTTON_HELD
#define S_ROLLER_BUTTON_HELD "Hold — release to stop the shutter"
#endif
#ifndef S_PANEL_MINUS
#define S_PANEL_MINUS "Minus"
#endif
#ifndef S_PANEL_PLUS
#define S_PANEL_PLUS "Plus"
#endif
#ifndef S_PANEL_OK
#define S_PANEL_OK "Menu / OK (hold 1s: menu)"
#endif
#ifndef S_CONFIG_MODE
#define S_CONFIG_MODE "Config mode"
#endif
#ifndef S_RESISTOR_LADDER_PARAMETERS
#define S_RESISTOR_LADDER_PARAMETERS "Resistor Ladder Parameters"
#endif
#ifndef S_LADDER_BUTTON_COUNT_FMT
#define S_LADDER_BUTTON_COUNT_FMT "Resistor ladder %s button count"
#endif
#ifndef S_LADDER_BUTTON_VALUE_FMT
#define S_LADDER_BUTTON_VALUE_FMT "%s button %u value"
#endif
#ifndef S_LADDER_BUTTON_TOLERANCE_FMT
#define S_LADDER_BUTTON_TOLERANCE_FMT "%s button %u tolerance"
#endif
#ifndef S_LADDER_BUTTON_TYPE_FMT
#define S_LADDER_BUTTON_TYPE_FMT "%s button %u type"
#endif
#ifndef S_LADDER_BUTTON_GROUP_FMT
#define S_LADDER_BUTTON_GROUP_FMT "%s button %u control group"
#endif
#ifndef S_LADDER_BUTTON_FUNCTION_FMT
#define S_LADDER_BUTTON_FUNCTION_FMT "%s button %u function"
#endif
#ifndef S_LADDER_BUTTON_CONFIG_FMT
#define S_LADDER_BUTTON_CONFIG_FMT "%s button %u configuration mode access"
#endif

// Output startup state
#ifndef S_STARTUP_STATE
#define S_STARTUP_STATE "Startup state"
#endif
#ifndef S_RESTORE
#define S_RESTORE "Restore"
#endif
#ifndef S_CHANNEL_NUM_FMT
#define S_CHANNEL_NUM_FMT "Channel %u"
#endif
#ifndef S_ERR_STARTUP_CHANNEL
#define S_ERR_STARTUP_CHANNEL "Invalid startup channel"
#endif
#ifndef S_ERR_STARTUP_MODE
#define S_ERR_STARTUP_MODE "Invalid startup mode"
#endif
#ifndef S_ERR_STARTUP_SAVE
#define S_ERR_STARTUP_SAVE "Startup settings save failed"
#endif

// Output protection
#ifndef S_BASIC_OUTPUT_PROTECTION
#define S_BASIC_OUTPUT_PROTECTION "Basic output protection"
#endif
#ifndef S_ALL_RELAYS
#define S_ALL_RELAYS "All relays"
#endif
#ifndef S_ADVANCED_OUTPUT_RULES
#define S_ADVANCED_OUTPUT_RULES "Advanced output rules"
#endif
#ifndef S_MEAS_TEMPERATURE_C
#define S_MEAS_TEMPERATURE_C "Temperature (C)"
#endif
#ifndef S_MEAS_CURRENT_L1
#define S_MEAS_CURRENT_L1 "Current L1 (A)"
#endif
#ifndef S_MEAS_POWER_L1
#define S_MEAS_POWER_L1 "Power L1 (W)"
#endif
#ifndef S_MEAS_VOLTAGE_L1
#define S_MEAS_VOLTAGE_L1 "Voltage L1 (V)"
#endif
#ifndef S_MEAS_HUMIDITY
#define S_MEAS_HUMIDITY "Humidity (%RH)"
#endif
#ifndef S_MEAS_SOURCE_STATE
#define S_MEAS_SOURCE_STATE "Source state"
#endif
#ifndef S_BASIC_RULE_SUMMARY_FMT
#define S_BASIC_RULE_SUMMARY_FMT "Output: %.60s\nSource: %.60s\nAction: turn OFF above %s%ld.%02ld"
#endif
#ifndef S_RULE
#define S_RULE "Rule"
#endif
#ifndef S_KEEP
#define S_KEEP "Keep"
#endif
#ifndef S_REMOVE
#define S_REMOVE "Remove"
#endif
#ifndef S_ADD_RULE
#define S_ADD_RULE "Add rule"
#endif
#ifndef S_SELECT_OUTPUT
#define S_SELECT_OUTPUT "Select output"
#endif
#ifndef S_SOURCE
#define S_SOURCE "Source"
#endif
#ifndef S_SELECT_MEASUREMENT
#define S_SELECT_MEASUREMENT "Select measurement"
#endif
#ifndef S_SELECT_SOURCE
#define S_SELECT_SOURCE "Select source"
#endif
#ifndef S_TURN_OFF_ABOVE
#define S_TURN_OFF_ABOVE "Turn off above"
#endif
#ifndef S_PROTECTION_SAVED
#define S_PROTECTION_SAVED "Output protection saved"
#endif
#ifndef S_PROTECTION_NOT_SAVED
#define S_PROTECTION_NOT_SAVED "Protection settings not saved"
#endif
#ifndef S_VIRTUAL_RELAY_FMT
#define S_VIRTUAL_RELAY_FMT "Virtual relay [%u]"
#endif
#ifndef S_UNAVAILABLE_OUTPUT_FMT
#define S_UNAVAILABLE_OUTPUT_FMT "Unavailable output [%u]"
#endif
#ifndef S_RGBCCT_OUTPUT
#define S_RGBCCT_OUTPUT "RGB/CCT output"
#endif
#ifndef S_EXPANDER_OUTPUT
#define S_EXPANDER_OUTPUT "Expander output"
#endif
#ifndef S_ZIGBEE_BUTTON
#define S_ZIGBEE_BUTTON "Zigbee button"
#endif
#ifndef S_ZIGBEE_BINARY
#define S_ZIGBEE_BINARY "Zigbee binary"
#endif
#ifndef S_BINARY_INPUT
#define S_BINARY_INPUT "Binary input"
#endif
#ifndef S_PRESSING_1X
#define S_PRESSING_1X "Pressing 1x"
#endif
#ifndef S_PRESSING_2X
#define S_PRESSING_2X "Pressing 2x"
#endif
#ifndef S_PRESS
#define S_PRESS "press"
#endif
#ifndef S_RELEASE
#define S_RELEASE "release"
#endif
#ifndef S_HOLD
#define S_HOLD "hold"
#endif
#ifndef S_CONFIGURED_RULES
#define S_CONFIGURED_RULES "Configured rules"
#endif
#ifndef S_NO_RULES
#define S_NO_RULES "No rules configured"
#endif
#ifndef S_RULE_OUTPUT_FMT
#define S_RULE_OUTPUT_FMT "Output: %s"
#endif
#ifndef S_RULE_SOURCE_FMT
#define S_RULE_SOURCE_FMT "Source: %s"
#endif
#ifndef S_RULE_WHEN_SOURCE_FMT
#define S_RULE_WHEN_SOURCE_FMT "When source %s: turn %s"
#endif
#ifndef S_RULE_WHEN_BELOW_FMT
#define S_RULE_WHEN_BELOW_FMT "When below %s: turn %s"
#endif
#ifndef S_RULE_WHEN_ABOVE_FMT
#define S_RULE_WHEN_ABOVE_FMT "When above %s: turn %s"
#endif
#ifndef S_RULE_DELAY_FMT
#define S_RULE_DELAY_FMT "Delay: %u s"
#endif
#ifndef S_RULE_TRIGGER_EVENT_FMT
#define S_RULE_TRIGGER_EVENT_FMT "Trigger: %s: %s"
#endif
#ifndef S_RULE_TRIGGER_TURNS_FMT
#define S_RULE_TRIGGER_TURNS_FMT "Trigger: %s turns %s"
#endif
#ifndef S_RULE_ACTION_FMT
#define S_RULE_ACTION_FMT "Action: turn %s after at least %u s"
#endif
#ifndef S_RULE_CONDITION_BELOW_FMT
#define S_RULE_CONDITION_BELOW_FMT "Condition: %s below %s"
#endif
#ifndef S_RULE_CONDITION_ABOVE_FMT
#define S_RULE_CONDITION_ABOVE_FMT "Condition: %s above %s"
#endif
#ifndef S_WHEN_SOURCE
#define S_WHEN_SOURCE "When source"
#endif
#ifndef S_TURNS_ON
#define S_TURNS_ON "Turns ON"
#endif
#ifndef S_TURNS_OFF
#define S_TURNS_OFF "Turns OFF"
#endif
#ifndef S_MEAS_ABOVE_THRESHOLD
#define S_MEAS_ABOVE_THRESHOLD "Measurement above threshold"
#endif
#ifndef S_MEAS_BELOW_THRESHOLD
#define S_MEAS_BELOW_THRESHOLD "Measurement below threshold"
#endif
#ifndef S_FOLLOW_SOURCE
#define S_FOLLOW_SOURCE "Follow source state (two immediate rules)"
#endif
#ifndef S_SOURCE_THRESHOLD
#define S_SOURCE_THRESHOLD "Source threshold"
#endif
#ifndef S_THEN_SET_OUTPUT
#define S_THEN_SET_OUTPUT "Then set output"
#endif
#ifndef S_DELAY_S
#define S_DELAY_S "Delay (s, 0 = none)"
#endif
#ifndef S_OPTIONAL_MEASUREMENT
#define S_OPTIONAL_MEASUREMENT "Optional measurement"
#endif
#ifndef S_NO_MEAS_CONDITION
#define S_NO_MEAS_CONDITION "No measurement condition"
#endif
#ifndef S_MEAS_CONDITION
#define S_MEAS_CONDITION "Measurement condition"
#endif
#ifndef S_BELOW
#define S_BELOW "Below"
#endif
#ifndef S_ABOVE
#define S_ABOVE "Above"
#endif
#ifndef S_MEAS_THRESHOLD
#define S_MEAS_THRESHOLD "Measurement threshold"
#endif
#ifndef S_RULES_HINT
#define S_RULES_HINT "Source threshold applies to measurement sources. Optional measurement applies to relay, binary input and button sources."
#endif
#ifndef S_RULE_ERR_MATCHING
#define S_RULE_ERR_MATCHING "Rule: choose a matching source event; a measurement source cannot use a second measurement"
#endif
#ifndef S_RULE_ERR_DUP_THRESHOLD
#define S_RULE_ERR_DUP_THRESHOLD "Rule: this source, threshold direction and action already exist"
#endif
#ifndef S_RULE_ERR_CONFLICT
#define S_RULE_ERR_CONFLICT "Rule: conflicting measurement thresholds"
#endif
#ifndef S_RULE_ERR_INVALID
#define S_RULE_ERR_INVALID "Rule: invalid output, source, event or measurement"
#endif
#ifndef S_RULE_ERR_DUP_EVENT
#define S_RULE_ERR_DUP_EVENT "Rule: this source, event and action already exist"
#endif

// Additional settings
#ifndef S_GENERAL
#define S_GENERAL "General"
#endif
#ifndef S_LED_ON_WHEN_CONNECTED
#define S_LED_ON_WHEN_CONNECTED "ON - WHEN CONNECTED"
#endif
#ifndef S_LED_OFF_WHEN_CONNECTED
#define S_LED_OFF_WHEN_CONNECTED "OFF - WHEN CONNECTED"
#endif
#ifndef S_LED_ALWAYS_OFF
#define S_LED_ALWAYS_OFF "ALWAYS OFF"
#endif
#ifndef S_MULTICLICK_TIME
#define S_MULTICLICK_TIME "Multiclick detection time [s]"
#endif
#ifndef S_HOLD_TIME
#define S_HOLD_TIME "Hold detection time [s]"
#endif
#ifndef S_LOCAL_WEB_SERVER
#define S_LOCAL_WEB_SERVER "Enable local web server after network connection"
#endif

// Ethernet
#ifndef S_ENABLE_ETHERNET
#define S_ENABLE_ETHERNET "Enable Ethernet"
#endif
#ifndef S_ETHERNET_NETWORK
#define S_ETHERNET_NETWORK "Ethernet network"
#endif
#ifndef S_ETHERNET_HARDWARE
#define S_ETHERNET_HARDWARE "Ethernet hardware"
#endif
#ifndef S_LAN_PRESET_HINT
#define S_LAN_PRESET_HINT "Select a board preset or adjust its settings. Save and restart to apply."
#endif
#ifndef S_BOARD_PRESET
#define S_BOARD_PRESET "Board preset"
#endif
#ifndef S_CURRENT_CUSTOM
#define S_CURRENT_CUSTOM "Current / Custom"
#endif
#ifndef S_PHY_ADDRESS
#define S_PHY_ADDRESS "PHY address"
#endif
#ifndef S_POWER_GPIO
#define S_POWER_GPIO "POWER GPIO (-1: disabled)"
#endif
#ifndef S_CLOCK_50MHZ
#define S_CLOCK_50MHZ "Clock (50 MHz)"
#endif
#ifndef S_EXTERNAL_INPUT
#define S_EXTERNAL_INPUT "external input"
#endif
#ifndef S_OUTPUT_LOWER
#define S_OUTPUT_LOWER "output"
#endif
#ifndef S_LAN_POE_HINT
#define S_LAN_POE_HINT "For ESP32-PoE with PHY_PWR on GPIO12, set POWER to 12. Use the PHY address and clock specified by the board."
#endif
#ifndef S_LAN_POWER_HINT
#define S_LAN_POWER_HINT "POWER controls PHY power; separate reset and polarity are not configurable. LAN8710A requires hardware verification."
#endif

// MQTT
#ifndef S_MQTT_SETTINGS
#define S_MQTT_SETTINGS "MQTT Settings"
#endif
#ifndef S_MQTT_PROTOCOL
#define S_MQTT_PROTOCOL "MQTT protocol"
#endif
#ifndef S_ONE_PROTOCOL_ESP8266_MQTT
#define S_ONE_PROTOCOL_ESP8266_MQTT "ESP8266 runs one protocol at a time: enabling MQTT disables SUPLA."
#endif
#ifndef S_MQTT_CA
#define S_MQTT_CA "Broker CA certificate (PEM)"
#endif
#ifndef S_MQTT_CA_REQUIRED
#define S_MQTT_CA_REQUIRED "Required when verification is enabled"
#endif
#ifndef S_MQTT_CA_SYSTEM
#define S_MQTT_CA_SYSTEM "Leave empty to use the system CA bundle"
#endif
#ifndef S_MQTT_VERIFY
#define S_MQTT_VERIFY "Broker certificate verification"
#endif
#ifndef S_YES
#define S_YES "YES"
#endif
#ifndef S_NO
#define S_NO "NO"
#endif
#ifndef S_NO_INSECURE
#define S_NO_INSECURE "NO (INSECURE)"
#endif
#ifndef S_NO_INSECURE_LEGACY
#define S_NO_INSECURE_LEGACY "NO (INSECURE, LEGACY)"
#endif
#ifndef S_PORT
#define S_PORT "Port"
#endif
#ifndef S_AUTH
#define S_AUTH "Auth"
#endif
#ifndef S_USERNAME
#define S_USERNAME "Username"
#endif
#ifndef S_MQTT_PASSWORD
#define S_MQTT_PASSWORD "Password (required, max 255)"
#endif
#ifndef S_TOPIC_PREFIX
#define S_TOPIC_PREFIX "Topic prefix"
#endif

// HVAC
#ifndef S_HVAC_CHANNEL_FUNCTION
#define S_HVAC_CHANNEL_FUNCTION "Channel function"
#endif
#ifndef S_HVAC_ROOM_THERMOSTAT
#define S_HVAC_ROOM_THERMOSTAT "Room thermostat"
#endif
#ifndef S_HVAC_DHW
#define S_HVAC_DHW "Domestic hot water"
#endif
#ifndef S_HVAC_HEAT_COOL
#define S_HVAC_HEAT_COOL "Heat + cool"
#endif
#ifndef S_HVAC_DIFFERENTIAL
#define S_HVAC_DIFFERENTIAL "Differential"
#endif
#ifndef S_HVAC_ROOM_THERMOSTAT_FUNCTION
#define S_HVAC_ROOM_THERMOSTAT_FUNCTION "Room thermostat function"
#endif
#ifndef S_HVAC_HEAT
#define S_HVAC_HEAT "Heat"
#endif
#ifndef S_HVAC_COOL
#define S_HVAC_COOL "Cool"
#endif
#ifndef S_HVAC_MASTER
#define S_HVAC_MASTER "Master thermostat"
#endif
#ifndef S_NOT_SET
#define S_NOT_SET "Not set"
#endif
#ifndef S_HVAC_MODE
#define S_HVAC_MODE "Mode"
#endif
#ifndef S_HVAC_OFF
#define S_HVAC_OFF "Off"
#endif
#ifndef S_HVAC_TURN_ON
#define S_HVAC_TURN_ON "Turn on"
#endif
#ifndef S_HVAC_WEEKLY
#define S_HVAC_WEEKLY "Weekly schedule"
#endif
#ifndef S_HVAC_HEAT_SETPOINT
#define S_HVAC_HEAT_SETPOINT "Heating temperature setpoint [°C]"
#endif
#ifndef S_HVAC_COOL_SETPOINT
#define S_HVAC_COOL_SETPOINT "Cooling temperature setpoint [°C]"
#endif
#ifndef S_HVAC_THERMOMETERS
#define S_HVAC_THERMOMETERS "Thermometers configuration"
#endif
#ifndef S_HVAC_MAIN_THERMOMETER
#define S_HVAC_MAIN_THERMOMETER "Main thermometer channel number"
#endif
#ifndef S_THERMOMETER_FMT
#define S_THERMOMETER_FMT "Thermometer #%d"
#endif
#ifndef S_HVAC_AUX_THERMOMETER
#define S_HVAC_AUX_THERMOMETER "Auxiliary thermometer channel number"
#endif
#ifndef S_HVAC_AUX_TYPE
#define S_HVAC_AUX_TYPE "Auxiliary thermometer type"
#endif
#ifndef S_HVAC_FLOOR
#define S_HVAC_FLOOR "Floor"
#endif
#ifndef S_HVAC_WATER
#define S_HVAC_WATER "Water"
#endif
#ifndef S_HVAC_GENERIC_COOLER
#define S_HVAC_GENERIC_COOLER "Generic cooler"
#endif
#ifndef S_HVAC_GENERIC_HEATER
#define S_HVAC_GENERIC_HEATER "Generic heater"
#endif
#ifndef S_HVAC_AUX_MINMAX_ENABLE
#define S_HVAC_AUX_MINMAX_ENABLE "Enable auxiliary min. and max. setpoints"
#endif
#ifndef S_HVAC_AUX_MIN_SETPOINT
#define S_HVAC_AUX_MIN_SETPOINT "Aux min. temperature setpoint [°C]"
#endif
#ifndef S_HVAC_AUX_MAX_SETPOINT
#define S_HVAC_AUX_MAX_SETPOINT "Aux max. temperature setpoint [°C]"
#endif
#ifndef S_HVAC_ABS_LIMITS
#define S_HVAC_ABS_LIMITS "Absolute temperature limits"
#endif
#ifndef S_HVAC_INVALID_LIMITS
#define S_HVAC_INVALID_LIMITS "Invalid limits: minimum must be less than maximum."
#endif
#ifndef S_HVAC_INVALID_CONFIG
#define S_HVAC_INVALID_CONFIG "Invalid HVAC settings or temperatures outside the range."
#endif
#ifndef S_HVAC_INVALID_SCHEDULE
#define S_HVAC_INVALID_SCHEDULE "The schedule conflicts with the new limits."
#endif
#ifndef S_HVAC_ROOM_MIN
#define S_HVAC_ROOM_MIN "Room min. temperature [°C]"
#endif
#ifndef S_HVAC_ROOM_MAX
#define S_HVAC_ROOM_MAX "Room max. temperature [°C]"
#endif
#ifndef S_HVAC_AUX_MIN
#define S_HVAC_AUX_MIN "Aux min. temperature [°C]"
#endif
#ifndef S_HVAC_AUX_MAX
#define S_HVAC_AUX_MAX "Aux max. temperature [°C]"
#endif
#ifndef S_HVAC_ANTIFREEZE_SECTION
#define S_HVAC_ANTIFREEZE_SECTION "Anti freeze and overheat protection"
#endif
#ifndef S_HVAC_ANTIFREEZE_ENABLE
#define S_HVAC_ANTIFREEZE_ENABLE "Enable anti-freeze and overheat protection"
#endif
#ifndef S_HVAC_FREEZE_PROTECTION
#define S_HVAC_FREEZE_PROTECTION "Freeze protection [°C]"
#endif
#ifndef S_HVAC_OVERHEAT_PROTECTION
#define S_HVAC_OVERHEAT_PROTECTION "Overheat protection [°C]"
#endif
#ifndef S_HVAC_BEHAVIOR
#define S_HVAC_BEHAVIOR "Behavior settings"
#endif
#ifndef S_HVAC_SENSOR_OFF
#define S_HVAC_SENSOR_OFF "Turn off based on sensor state"
#endif
#ifndef S_HVAC_USE_SENSOR_FMT
#define S_HVAC_USE_SENSOR_FMT "Use sensor #%d"
#endif
#ifndef S_HVAC_PUMP
#define S_HVAC_PUMP "Pump switch"
#endif
#ifndef S_HVAC_PUMP_FMT
#define S_HVAC_PUMP_FMT "Pump switch #%d"
#endif
#ifndef S_HVAC_HOCS
#define S_HVAC_HOCS "Heat or cold source switch"
#endif
#ifndef S_HVAC_HOCS_FMT
#define S_HVAC_HOCS_FMT "Heat or cold source switch #%d"
#endif
#ifndef S_HVAC_REMOTE_KEEP_FMT
#define S_HVAC_REMOTE_KEEP_FMT "Remote channel #%lu - keep assignment"
#endif
#ifndef S_HVAC_ALGORITHM
#define S_HVAC_ALGORITHM "Algorithm"
#endif
#ifndef S_HVAC_ONOFF_MIDDLE
#define S_HVAC_ONOFF_MIDDLE "On/Off middle"
#endif
#ifndef S_HVAC_ONOFF_AT_MOST
#define S_HVAC_ONOFF_AT_MOST "On/Off at most"
#endif
#ifndef S_HVAC_HISTERESIS
#define S_HVAC_HISTERESIS "Histeresis [°C]"
#endif
#ifndef S_HVAC_MIN_ON
#define S_HVAC_MIN_ON "Minimum ON time before output can be turned off [s]"
#endif
#ifndef S_HVAC_MIN_OFF
#define S_HVAC_MIN_OFF "Minimum OFF time before output can be turned on [s]"
#endif
#ifndef S_HVAC_ERROR_VALUE
#define S_HVAC_ERROR_VALUE "Output value on error"
#endif
#ifndef S_HVAC_SETPOINT_MANUAL
#define S_HVAC_SETPOINT_MANUAL "Temperature setpoint change switches to manual mode"
#endif

// Wi-Fi
#ifndef S_ENABLE_WIFI
#define S_ENABLE_WIFI "Enable Wi-Fi"
#endif
#ifndef S_NETWORK_NAME
#define S_NETWORK_NAME "Network name"
#endif
#ifndef S_WIFI_FOUND_FMT
#define S_WIFI_FOUND_FMT "Wi-Fi: \"%s\" found, RSSI %d dBm, quality %d%%"
#endif
#ifndef S_WIFI_SCAN_FOUND_FMT
#define S_WIFI_SCAN_FOUND_FMT "Found in Wi-Fi scan: RSSI %d dBm, quality %d%%"
#endif
#ifndef S_WIFI_NOT_FOUND_FMT
#define S_WIFI_NOT_FOUND_FMT "Wi-Fi: \"%s\" was not found in the latest scan"
#endif
#ifndef S_WIFI_NOT_FOUND_WARNING
#define S_WIFI_NOT_FOUND_WARNING "Warning: this network was not found in the latest Wi-Fi scan"
#endif
#ifndef S_WIFI_SCAN_STALE
#define S_WIFI_SCAN_STALE "Wi-Fi scan result is no longer fresh"
#endif
#ifndef S_WIFI_SCAN_NOT_AVAILABLE
#define S_WIFI_SCAN_NOT_AVAILABLE "Wi-Fi scan result is not available yet"
#endif

// Network address (Wi-Fi, Ethernet)
#ifndef S_IP_CONFIGURATION
#define S_IP_CONFIGURATION "IP configuration"
#endif
#ifndef S_DHCP_RECOMMENDED
#define S_DHCP_RECOMMENDED "DHCP (recommended)"
#endif
#ifndef S_STATIC
#define S_STATIC "Static"
#endif
#ifndef S_IP_ADDRESS
#define S_IP_ADDRESS "IP address"
#endif
#ifndef S_IP_ADDRESS_HINT
#define S_IP_ADDRESS_HINT "Enter an IPv4 address, e.g. 192.168.1.100"
#endif
#ifndef S_SUBNET_MASK
#define S_SUBNET_MASK "Subnet mask"
#endif
#ifndef S_SUBNET_MASK_PLACEHOLDER
#define S_SUBNET_MASK_PLACEHOLDER "255.255.255.0 or /24"
#endif
#ifndef S_SUBNET_MASK_HINT
#define S_SUBNET_MASK_HINT "Enter a subnet mask or prefix, e.g. 255.255.255.0 or /24"
#endif
#ifndef S_GATEWAY
#define S_GATEWAY "Gateway"
#endif
#ifndef S_GATEWAY_HINT
#define S_GATEWAY_HINT "Enter an IPv4 gateway address, e.g. 192.168.1.1"
#endif
#ifndef S_DNS1_HINT
#define S_DNS1_HINT "Enter an IPv4 DNS server address, e.g. 8.8.8.8"
#endif
#ifndef S_DNS2_OPTIONAL
#define S_DNS2_OPTIONAL "DNS 2 (optional)"
#endif
#ifndef S_DNS2_HINT
#define S_DNS2_HINT "Enter an optional IPv4 DNS server address, e.g. 8.8.4.4"
#endif

// Supla protocol
#ifndef S_SUPLA_PROTOCOL
#define S_SUPLA_PROTOCOL "Supla protocol"
#endif
#ifndef S_ONE_PROTOCOL_ESP8266
#define S_ONE_PROTOCOL_ESP8266 "ESP8266 runs one protocol at a time: enabling SUPLA disables MQTT."
#endif
#ifndef S_SERVER
#define S_SERVER "Server"
#endif
#ifndef S_CUSTOM_SERVER_PLACEHOLDER
#define S_CUSTOM_SERVER_PLACEHOLDER "Custom server (leave empty for official servers)"
#endif
#ifndef S_EMAIL
#define S_EMAIL "E-mail"
#endif
#ifndef S_CERTIFICATE_VERIFICATION
#define S_CERTIFICATE_VERIFICATION "Certificate verification"
#endif
#ifndef S_CUSTOM_CA
#define S_CUSTOM_CA "Custom CA"
#endif
#ifndef S_SKIP_CERTIFICATE_VERIFICATION
#define S_SKIP_CERTIFICATE_VERIFICATION "Skip certificate verification (INSECURE)"
#endif
#ifndef S_CUSTOM_CA_PEM
#define S_CUSTOM_CA_PEM "Custom CA (paste here CA certificate in PEM format)"
#endif

// User authentication
#ifndef S_USER_AUTHENTICATION
#define S_USER_AUTHENTICATION "User authentication"
#endif
#ifndef S_USER_NAME
#define S_USER_NAME "User name"
#endif

// Direct Links
#ifndef S_DL_INVALID_URL
#define S_DL_INVALID_URL "Invalid URL"
#endif
#ifndef S_DL_NO_RAM_HTTPS
#define S_DL_NO_RAM_HTTPS "Insufficient RAM for HTTPS"
#endif
#ifndef S_DL_NO_RAM_TLS
#define S_DL_NO_RAM_TLS "Insufficient RAM for TLS negotiation"
#endif
#ifndef S_DL_WAIT_TIME
#define S_DL_WAIT_TIME "Waiting for SUPLA time sync"
#endif
#ifndef S_DL_CONN_ERROR
#define S_DL_CONN_ERROR "Connection / TLS error"
#endif
#ifndef S_DL_REQ_TOO_LONG
#define S_DL_REQ_TOO_LONG "Request too long"
#endif
#ifndef S_DL_READING
#define S_DL_READING "Reading"
#endif
#ifndef S_DL_INVALID_JSON
#define S_DL_INVALID_JSON "Invalid JSON / measurement"
#endif
#ifndef S_DL_SOURCE_OFFLINE
#define S_DL_SOURCE_OFFLINE "Source offline"
#endif
#ifndef S_DL_JSON_TOO_BIG
#define S_DL_JSON_TOO_BIG "Invalid or oversized JSON"
#endif
#ifndef S_DL_HEADERS_TOO_LARGE
#define S_DL_HEADERS_TOO_LARGE "HTTP headers too large"
#endif
#ifndef S_DL_BAD_CHUNKED
#define S_DL_BAD_CHUNKED "Invalid chunked HTTP response"
#endif
#ifndef S_DL_EXPECTED_200
#define S_DL_EXPECTED_200 "HTTP: expected 200"
#endif
#ifndef S_DL_AMBIGUOUS
#define S_DL_AMBIGUOUS "Ambiguous HTTP response"
#endif
#ifndef S_DL_EMPTY
#define S_DL_EMPTY "Empty response"
#endif
#ifndef S_DL_BAD_LENGTH
#define S_DL_BAD_LENGTH "Invalid HTTP content length"
#endif
#ifndef S_DL_BAD_ENCODING
#define S_DL_BAD_ENCODING "Unsupported HTTP transfer encoding"
#endif
#ifndef S_DL_COMPRESSION
#define S_DL_COMPRESSION "Unsupported compression"
#endif
#ifndef S_DL_OUTDATED
#define S_DL_OUTDATED "Measurement outdated"
#endif
#ifndef S_DL_NO_NETWORK
#define S_DL_NO_NETWORK "Network unavailable"
#endif
#ifndef S_DL_TIMEOUT
#define S_DL_TIMEOUT "Response timeout"
#endif
#ifndef S_DL_INCOMPLETE
#define S_DL_INCOMPLETE "Incomplete HTTP response"
#endif
#ifndef S_DL_SENSORS
#define S_DL_SENSORS "Direct Link Sensors"
#endif
#ifndef S_DL_CHANGES_HINT
#define S_DL_CHANGES_HINT "Changes require saving and restarting the device. An empty URL removes the entry."
#endif
#ifndef S_DL_HTTPS_NOVERIFY
#define S_DL_HTTPS_NOVERIFY "HTTPS: server certificates are not verified. Use HTTP only on a trusted network."
#endif
#ifndef S_DL_HTTPS_CA
#define S_DL_HTTPS_CA "HTTPS: Certum Trusted Network CA and ISRG Root X1 certificates. Use HTTP only on a trusted network."
#endif
#ifndef S_DL_SOURCE_FMT
#define S_DL_SOURCE_FMT "Source %u / channel %u"
#endif
#ifndef S_MEASUREMENT_TYPE
#define S_MEASUREMENT_TYPE "Measurement type"
#endif
#ifndef S_TEMP_HUMIDITY
#define S_TEMP_HUMIDITY "Temperature and humidity"
#endif
#ifndef S_METER_1F
#define S_METER_1F "Single-phase energy meter"
#endif
#ifndef S_METER_3F
#define S_METER_3F "Three-phase energy meter"
#endif
#ifndef S_DISTANCE
#define S_DISTANCE "Distance"
#endif
#ifndef S_DEPTH
#define S_DEPTH "Depth"
#endif
#ifndef S_GENERAL_MEASUREMENT
#define S_GENERAL_MEASUREMENT "General purpose measurement"
#endif
#ifndef S_DL_IMPULSE_COUNTER
#define S_DL_IMPULSE_COUNTER "Impulse counter"
#endif
#ifndef S_READ_INTERVAL
#define S_READ_INTERVAL "Read interval (seconds)"
#endif
#ifndef S_SDM_METERS
#define S_SDM_METERS "SDM meters"
#define S_SDM_DIAGNOSTICS "Diagnostics"
#define S_SDM_GPIO "Assign one SDM RX and SDM TX pair in GPIO Functions."
#define S_SDM_HINT "Add up to 9 meters with unique addresses. Keep the channel order. SDM72D-M uses three channels. On V1 select the history profile to change the power channel to an electricity meter. On V2 and V1 with history, L1 energy in the app represents all three phases. SDM220-Standard reads energy only."
#define S_SDM_TOTAL "Three-phase total"
#define S_SDM_HISTORY "history"
#define S_SDM_INVALID "Check addresses, meter order and UART settings."
#define S_SDM_CONFIRM "I confirm the change to channels or measurements. Linked output protection rules may stop working."
#define S_SDM_CONFIRM_REQUIRED "This model changes channels or available measurements. Confirm the change in the SDM meters tab."
#define S_SDM_TEST "Read now"
#define S_SDM_AGE "Last reading (s)"
#define S_SDM_ERRORS "Errors"
#define S_SDM_PORT "Check GPIO, UART availability and channel numbers."
#endif
#ifndef S_STATE
#define S_STATE "State"
#endif
#ifndef S_STATUS
#define S_STATUS "Status"
#endif
#ifndef S_RESTART_REQUIRED_SHORT
#define S_RESTART_REQUIRED_SHORT "Restart required"
#endif
#ifndef S_DL_LAST_OK_FMT
#define S_DL_LAST_OK_FMT " / last successful reading: %lu s ago"
#endif
#ifndef S_DL_INVALID_SAVE
#define S_DL_INVALID_SAVE "Direct Links: invalid data, URL, or length limit exceeded."
#endif
#ifndef S_DL_SAVED
#define S_DL_SAVED "Direct Links saved. Restart the device."
#endif
#ifndef S_DL_SAVE_FAILED
#define S_DL_SAVE_FAILED "Direct Links: failed to save configuration."
#endif
#ifndef S_DL_CHANNEL_CONFLICT
#define S_DL_CHANNEL_CONFLICT "Channel number conflict"
#endif
#ifndef S_DL_NO_RAM
#define S_DL_NO_RAM "Insufficient RAM"
#endif
#ifndef S_DL_NO_RAM_CHANNEL
#define S_DL_NO_RAM_CHANNEL "Insufficient RAM for channel"
#endif
#ifndef S_DL_CANNOT_CREATE
#define S_DL_CANNOT_CREATE "Cannot create channel"
#endif
#ifndef S_DL_WAITING
#define S_DL_WAITING "Waiting for reading"
#endif

// ADC input
#ifndef S_ADC_MEASUREMENT
#define S_ADC_MEASUREMENT "Measurement"
#endif
#ifndef S_ADC_INTERVAL
#define S_ADC_INTERVAL "Measurement interval (ms)"
#endif
#ifndef S_ADC_SAMPLES
#define S_ADC_SAMPLES "Samples per measurement"
#endif
#ifndef S_ADC_RAW
#define S_ADC_RAW "Raw ADC reading"
#endif
#ifndef S_ADC_OUT1
#define S_ADC_OUT1 "Output value at point 1"
#endif
#ifndef S_ADC_OUT2
#define S_ADC_OUT2 "Output value at point 2"
#endif
#ifndef S_ADC_OUTSIDE
#define S_ADC_OUTSIDE "Outside calibration range"
#endif
#ifndef S_ADC_POINT1
#define S_ADC_POINT1 "Calibration - point 1"
#endif
#ifndef S_ADC_POINT2
#define S_ADC_POINT2 "Calibration - point 2"
#endif
#ifndef S_ADC_CAL_HINT
#define S_ADC_CAL_HINT "Set two different ADC readings and their corresponding output values. The output is calculated on a straight line between these points. Use the current reading to capture ADC, then enter the known value."
#endif
#ifndef S_ADC_OUTPUT_RANGE
#define S_ADC_OUTPUT_RANGE "Output range"
#endif
#ifndef S_ADC_ALLOW_BEYOND
#define S_ADC_ALLOW_BEYOND "Allow values beyond endpoints"
#endif
#ifndef S_ADC_LIMIT
#define S_ADC_LIMIT "Limit to endpoint values"
#endif
#ifndef S_ADC_USE_CURRENT
#define S_ADC_USE_CURRENT "Use current ADC reading"
#endif
#ifndef S_ADC_RANGE_HINT
#define S_ADC_RANGE_HINT "Example: for output values 0 and 100, limiting keeps the result between 0 and 100. Allowing values beyond endpoints can give results below 0 or above 100."
#endif
#ifndef S_ADC_ERR_DEFAULTS
#define S_ADC_ERR_DEFAULTS "Invalid ADC configuration; defaults used"
#endif
#ifndef S_ADC_ERR_REMOVE
#define S_ADC_ERR_REMOVE "Failed to remove ADC configuration"
#endif
#ifndef S_ADC_ERR_SAVE
#define S_ADC_ERR_SAVE "Failed to save ADC configuration"
#endif
#ifndef S_ADC_ERR_GPIO
#define S_ADC_ERR_GPIO "Invalid ADC GPIO or conflicting SUPLA channel"
#endif
#ifndef S_ADC_ERR_MEM_INPUT
#define S_ADC_ERR_MEM_INPUT "Insufficient memory for ADC input"
#endif
#ifndef S_ADC_ERR_MEM_SETTINGS
#define S_ADC_ERR_MEM_SETTINGS "Insufficient memory for ADC settings"
#endif
#ifndef S_ADC_ERR_INVALID
#define S_ADC_ERR_INVALID "Invalid ADC calibration, interval or sample count"
#endif
#ifndef S_ADC_SAVED
#define S_ADC_SAVED "ADC settings saved"
#endif

// Distance sensors
#ifndef S_DIST_ASSIGN_TRIG
#define S_DIST_ASSIGN_TRIG "Assign TRIG/ECHO in GPIO Functions."
#endif
#ifndef S_DIST_ASSIGN_I2C
#define S_DIST_ASSIGN_I2C "Assign SDA/SCL in GPIO Functions; I2C address 0x29."
#endif
#ifndef S_DIST_ENABLE_I2C
#define S_DIST_ENABLE_I2C "Enable or disable in I2C Sensors"
#endif
#ifndef S_TANK_LEVEL
#define S_TANK_LEVEL "Tank Level"
#endif
#ifndef S_DIST_MIN
#define S_DIST_MIN "Minimum distance [cm]"
#endif
#ifndef S_DIST_MAX
#define S_DIST_MAX "Maximum distance [cm]"
#endif
#ifndef S_DIST_INTERVAL
#define S_DIST_INTERVAL "Measurement interval [ms]"
#endif
#ifndef S_DIST_CORR_PCT
#define S_DIST_CORR_PCT "Measurement correction [%]"
#endif
#ifndef S_DIST_CORR_CM
#define S_DIST_CORR_CM "Measurement correction [cm]"
#endif
#ifndef S_TANK_CAL
#define S_TANK_CAL "Tank Level calibration"
#endif
#ifndef S_TANK_EMPTY
#define S_TANK_EMPTY "D0: empty tank distance [cm]"
#endif
#ifndef S_TANK_FULL
#define S_TANK_FULL "D100: full tank distance [cm]"
#endif
#ifndef S_DIST_ERR_FORM
#define S_DIST_ERR_FORM "Invalid or incomplete distance sensor form."
#endif
#ifndef S_DIST_ERR_CHECK
#define S_DIST_ERR_CHECK "Check distance range, interval and tank calibration."
#endif
#ifndef S_SENSOR_SAVE_FAILED
#define S_SENSOR_SAVE_FAILED "Cannot save sensor settings. Check GPIO configuration."
#endif
#ifndef S_SENSOR_SAVED_RESTART
#define S_SENSOR_SAVED_RESTART "Sensor settings saved. Restart to apply."
#endif

// Energy calibration (HLW8012)
#ifndef S_CALIBRATE_ENERGY_BTN
#define S_CALIBRATE_ENERGY_BTN "CALIBRATE ENERGY"
#endif
#ifndef S_CALIBRATION_LC
#define S_CALIBRATION_LC "calibration"
#endif
#ifndef S_HLW_LOAD_HINT
#define S_HLW_LOAD_HINT "Connect stable load (e.g. 60W / 100W / 1000W) before calibration"
#endif
#ifndef S_POWER
#define S_POWER "Power"
#endif
#ifndef S_REF_POWER
#define S_REF_POWER "Reference power (W)"
#endif
#ifndef S_REF_VOLTAGE
#define S_REF_VOLTAGE "Reference voltage (V)"
#endif
#ifndef S_REF_CURRENT
#define S_REF_CURRENT "Reference current (A)"
#endif
#ifndef S_CALIBRATE
#define S_CALIBRATE "Calibrate"
#endif
#ifndef S_HLW_REF_POWER_SET
#define S_HLW_REF_POWER_SET "Reference power set"
#endif
#ifndef S_HLW_REF_VOLTAGE_SET
#define S_HLW_REF_VOLTAGE_SET "Reference voltage set"
#endif
#ifndef S_HLW_INVALID
#define S_HLW_INVALID "Invalid calibration values"
#endif
#ifndef S_HLW_STARTING
#define S_HLW_STARTING "Starting calibration..."
#endif
#ifndef S_HLW_FAILED
#define S_HLW_FAILED "Calibration failed"
#endif
#ifndef S_HLW_DONE
#define S_HLW_DONE "Calibration completed"
#endif

// I2C sensors and diagnostics
#ifndef S_BME_ALTITUDE
#define S_BME_ALTITUDE "BME280 altitude (m)"
#endif
#ifndef S_BMP_ALTITUDE
#define S_BMP_ALTITUDE "BMP280 altitude (m)"
#endif
#ifndef S_BME_ALTITUDE_TITLE
#define S_BME_ALTITUDE_TITLE "Above sea level; empty = no correction"
#endif
#ifndef S_VL_SAVE_FAILED
#define S_VL_SAVE_FAILED "Cannot save VL53L0X settings. Check SDA/SCL and free channels."
#endif
#ifndef S_VL_SAVED
#define S_VL_SAVED "VL53L0X settings saved. Restart to apply."
#endif
#ifndef S_SCAN_I2C
#define S_SCAN_I2C "Scan I2C"
#endif
#ifndef S_DS1307_NOT_STARTED
#define S_DS1307_AUTO_START "DS1307 starts automatically after setting SDA and SCL for I2C 1 in GPIO Parameters and restarting."
#define S_DS1307_NOT_STARTED "DS1307 (I2C 1, 0x68): not started. Check the SDA and SCL assignments."
#define S_DS1307_READ_FAILED "DS1307 (I2C 1, 0x68): no valid response at startup."
#define S_DS1307_WAITING "DS1307 (I2C 1, 0x68): detected, waiting for SUPLA to set the time."
#define S_DS1307_TIME_LOADED "DS1307 (I2C 1, 0x68): device time loaded from the RTC at startup."
#define S_DS1307_SYNCED "DS1307 (I2C 1, 0x68): time synchronized with SUPLA."
#define S_DS1307_WRITE_FAILED "DS1307 (I2C 1, 0x68): could not write the time to the RTC."
#endif
#ifndef S_I2C_SCAN_FAILED
#define S_I2C_SCAN_FAILED "I2C scan failed."
#endif
#ifndef S_SCANNING
#define S_SCANNING "Scanning..."
#endif
#ifndef S_DETECTED_DEVICES
#define S_DETECTED_DEVICES "Detected devices"
#endif
#ifndef S_SCAN_COMPLETE
#define S_SCAN_COMPLETE "Scan complete"
#endif
#ifndef S_NO_DEVICES
#define S_NO_DEVICES "No devices found"
#endif
#ifndef S_SCAN_FAILED_BEFORE
#define S_SCAN_FAILED_BEFORE "Scan failed. Detected before error"
#endif
#ifndef S_UNKNOWN
#define S_UNKNOWN "Unknown"
#endif
#ifndef S_I2C_TX_ERROR_FMT
#define S_I2C_TX_ERROR_FMT "I2C %u, address 0x%02X: transmission error %u"
#endif
#ifndef S_ENTER_CONFIG_MODE
#define S_ENTER_CONFIG_MODE "Enter configuration mode"
#endif
#ifndef S_BUTTON_LOCK
#define S_BUTTON_LOCK "Momentary button lock"
#define S_BUTTON_LOCK_FMT "Button lock – group %u"
#endif
#ifndef S_BUTTON_LOCK_ALL
#define S_BUTTON_LOCK_ALL "All grouped buttons"
#define S_BUTTON_LOCK_SELECTED "Selected only"
#define S_BUTTON_LOCK_READ_ERROR "Could not read button lock settings."
#define S_BUTTON_LOCK_INCLUDE "Lock in “Selected only” mode"
#define S_LADDER_BUTTON_LOCK_FMT "%s button %u: lock in “Selected only” mode"
#endif
#ifndef S_10_CLICKS
#define S_10_CLICKS "10 clicks (default)"
#endif
#ifndef S_HOLD_5S
#define S_HOLD_5S "Hold for 5 seconds"
#endif
#ifndef S_GESTURE_HINT
#define S_GESTURE_HINT "Applies to buttons with config mode enabled. Display panel buttons on expanders also support the 10-click gesture. For other display panel buttons, enter configuration mode from the display menu. Save and restart to apply."
#endif

// Firmware update
#ifndef S_FW_UPDATE
#define S_FW_UPDATE "Firmware update"
#endif
#ifndef S_OTA_UNAVAILABLE
#define S_OTA_UNAVAILABLE "OTA unavailable: no update partition"
#endif
#ifndef S_ONLINE_UPDATE
#define S_ONLINE_UPDATE "Online update"
#endif
#ifndef S_CHECK_UPDATE
#define S_CHECK_UPDATE "Check update"
#endif
#ifndef S_UPDATE_FIRMWARE
#define S_UPDATE_FIRMWARE "Update firmware"
#endif
#ifndef S_MANUAL_UPDATE
#define S_MANUAL_UPDATE "Manual update"
#endif
#ifndef S_UPLOAD_FIRMWARE
#define S_UPLOAD_FIRMWARE "Upload firmware"
#endif
#ifndef S_OTA_CHECK_FAILED
#define S_OTA_CHECK_FAILED "Check failed"
#endif
#ifndef S_OTA_NO_UPDATES
#define S_OTA_NO_UPDATES "No updates available"
#endif
#ifndef S_OTA_BUILDER
#define S_OTA_BUILDER "Builder preparing firmware..."
#endif
#ifndef S_OTA_NEW
#define S_OTA_NEW "New firmware available"
#endif
#ifndef S_OTA_DOWNLOADING
#define S_OTA_DOWNLOADING "Downloading firmware..."
#endif
#ifndef S_OTA_NO_SPACE_STAGE2
#define S_OTA_NO_SPACE_STAGE2 "Not enough OTA space. Installing Stage2 recovery..."
#endif
#ifndef S_OTA_STAGE2_OK
#define S_OTA_STAGE2_OK "Stage2 installed. Rebooting into recovery updater..."
#endif
#ifndef S_OTA_STAGE2_FAILED
#define S_OTA_STAGE2_FAILED "Stage2 installation or contract save failed"
#endif
#ifndef S_OTA_FAILED
#define S_OTA_FAILED "Update failed"
#endif
#ifndef S_OTA_SUCCESS
#define S_OTA_SUCCESS "Update successful. Rebooting..."
#endif
#ifndef S_OTA_UNKNOWN
#define S_OTA_UNKNOWN "Unknown update status"
#endif
#ifndef S_OTA_UPLOADING
#define S_OTA_UPLOADING "Uploading firmware..."
#endif
#ifndef S_OTA_NO_SPACE
#define S_OTA_NO_SPACE "Not enough OTA space"
#endif
#ifndef S_OTA_CANNOT_BEGIN
#define S_OTA_CANNOT_BEGIN "Cannot begin update"
#endif
#ifndef S_OTA_WRITE_ERROR
#define S_OTA_WRITE_ERROR "Write error"
#endif
#ifndef S_OTA_CONTRACT_FAILED
#define S_OTA_CONTRACT_FAILED "Stage2 contract save failed"
#endif
#ifndef S_OTA_COMPLETE
#define S_OTA_COMPLETE "Update complete. Rebooting..."
#endif
#ifndef S_OTA_ABORTED
#define S_OTA_ABORTED "Update aborted"
#endif
#ifndef S_OTA_UPLOADED
#define S_OTA_UPLOADED "Firmware uploaded. Rebooting..."
#endif

// Templates
#ifndef S_TPL_SLOTS_FMT
#define S_TPL_SLOTS_FMT "GPIO template has %u slots; firmware requires %u"
#endif
#ifndef S_TPL_SECOND_I2C
#define S_TPL_SECOND_I2C "GPIO template requires firmware with a second I2C bus"
#endif
#ifndef S_TPL_TFT_GPIO
#define S_TPL_TFT_GPIO "Invalid or occupied TFT GPIO"
#endif
#ifndef S_TPL_ADC_GPIO
#define S_TPL_ADC_GPIO "Invalid ADC GPIO"
#endif
#ifndef S_TPL_NO_CHANNEL
#define S_TPL_NO_CHANNEL "No free SUPLA channel for GPIO template"
#endif
#ifndef S_TPL_I2C_PINS
#define S_TPL_I2C_PINS "GPIO import changes I2C pins used by configured sensors"
#endif
#ifndef S_TPL_RANGE
#define S_TPL_RANGE "GPIO channel range exceeds SUPLA limit"
#endif
#ifndef S_TPL_OVERLAP
#define S_TPL_OVERLAP "GPIO template has overlapping SUPLA channels"
#endif
#ifndef S_TPL_ADC_SETTINGS
#define S_TPL_ADC_SETTINGS "Invalid ADC template settings"
#endif
#ifndef S_RESTART_PENDING
#define S_RESTART_PENDING "Configuration restart pending"
#endif
#ifndef S_TPL_NO_EXPANDERS
#define S_TPL_NO_EXPANDERS "GPIO expander support is not enabled in this firmware"
#endif
#ifndef S_TPL_BAD_GPIO
#define S_TPL_BAD_GPIO "Invalid GPIO array"
#endif
#ifndef S_TPL_BAD_LAN
#define S_TPL_BAD_LAN "Invalid LAN template settings"
#endif
#ifndef S_TPL_BAD_BTNADC
#define S_TPL_BAD_BTNADC "Invalid BTNADC array"
#endif
#ifndef S_TPL_BAD_BTNADC_VALUES
#define S_TPL_BAD_BTNADC_VALUES "Invalid BTNADC values or button count"
#endif
#ifndef S_TPL_ETH_GPIO
#define S_TPL_ETH_GPIO "Template assigns a channel to an Ethernet GPIO"
#endif
#ifndef S_TPL_ADC_INPUT
#define S_TPL_ADC_INPUT "ADC template requires an ADC input (ADC1 on ESP32)"
#endif
#ifndef S_TPL_BTNADC_GPIO
#define S_TPL_BTNADC_GPIO "BTNADC requires exactly one available resistor ladder GPIO"
#endif
#ifndef S_TPL_LAN_SAVE
#define S_TPL_LAN_SAVE "Could not save LAN template settings"
#endif
#ifndef S_TPL_BTNADC_FAILED
#define S_TPL_BTNADC_FAILED "Failed to configure BTNADC"
#endif
#ifndef S_TPL_ADC_MISMATCH
#define S_TPL_ADC_MISMATCH "ADC settings do not match template GPIO assignments"
#endif
#ifndef S_TPL_APPLIED
#define S_TPL_APPLIED "Template applied"
#endif
#ifndef S_TPL_INVALID_JSON
#define S_TPL_INVALID_JSON "Invalid template JSON"
#endif
#ifndef S_TPL_IMPORT
#define S_TPL_IMPORT "Template Import"
#endif
#ifndef S_TPL_IMPORT_JSON
#define S_TPL_IMPORT_JSON "Template Import: GPIO or EXPANDERS JSON"
#endif
#ifndef S_TPL_LIST
#define S_TPL_LIST "Templates list"
#endif
#ifndef S_EXAMPLE
#define S_EXAMPLE "Example"
#endif
#ifndef S_TAB_GROUPS
#define S_TAB_GROUPS "Device groups"
#endif
#ifndef S_TAB_DEVICES
#define S_TAB_DEVICES "Devices"
#endif
#ifndef S_TAB_PINS
#define S_TAB_PINS "Pins"
#endif
#ifndef S_TAB_NETWORK_SERVICES
#define S_TAB_NETWORK_SERVICES "Network services"
#endif
#ifndef S_TAB_BUTTONS
#define S_TAB_BUTTONS "Buttons"
#endif
#ifndef S_TAB_PROFILES
#define S_TAB_PROFILES "Profiles"
#endif
#ifndef S_TAB_DIAGNOSTICS
#define S_TAB_DIAGNOSTICS "Diagnostics"
#endif
#ifndef S_TPL_IMPORT_TAB
#define S_TPL_IMPORT_TAB "Import JSON"
#endif
#ifndef S_TPL_EXPORT_TAB
#define S_TPL_EXPORT_TAB "Export JSON"
#endif
#ifndef S_TPL_CURRENT
#define S_TPL_CURRENT "Current Template"
#endif
#ifndef S_TPL_UNSUPPORTED
#define S_TPL_UNSUPPORTED "Some configured channels are not supported by the Tasmota template format"
#endif
#ifndef S_TPL_APPLY
#define S_TPL_APPLY "Apply template"
#endif
#ifndef S_TPL_EMPTY
#define S_TPL_EMPTY "Template JSON was not received or is empty"
#endif

// Backup, authentication, Ethernet hardware
#ifndef S_BACKUP_TAB
#define S_BACKUP_TAB "Backup"
#endif
#ifndef S_BACKUP_RESTORE
#define S_BACKUP_RESTORE "Backup / Restore"
#endif
#ifndef S_BACKUP_HINT
#define S_BACKUP_HINT "Backup contains the device configuration, including credentials."
#endif
#ifndef S_BACKUP_DOWNLOAD
#define S_BACKUP_DOWNLOAD "Download backup"
#endif
#ifndef S_BACKUP_MOUNT_FAILED
#define S_BACKUP_MOUNT_FAILED "Backup mount failed"
#endif
#ifndef S_BACKUP_OPEN_FAILED
#define S_BACKUP_OPEN_FAILED "Backup open failed"
#endif
#ifndef S_RESTORED
#define S_RESTORED "Configuration restored. Rebooting..."
#endif
#ifndef S_RESTORE_FAILED
#define S_RESTORE_FAILED "Configuration restore failed"
#endif
#ifndef S_SETTINGS_SAVED
#define S_SETTINGS_SAVED "Settings saved"
#endif
#ifndef S_LAN_ERR_INVALID
#define S_LAN_ERR_INVALID "Invalid or conflicting Ethernet hardware settings"
#endif
#ifndef S_LAN_ERR_ASSIGNED
#define S_LAN_ERR_ASSIGNED "Ethernet GPIO is already assigned to a channel"
#endif
#ifndef S_LAN_ERR_SAVE
#define S_LAN_ERR_SAVE "Could not save Ethernet settings"
#endif
#ifndef S_LAN_SAVED
#define S_LAN_SAVED "Ethernet settings saved. Restart to apply"
#endif

// I/O expanders
#ifndef S_DISPLAY
#define S_DISPLAY "Display"
#endif
#ifndef S_EXPANDER
#define S_EXPANDER "Expander"
#endif
#ifndef S_EXP_BUTTON_PARAMS
#define S_EXP_BUTTON_PARAMS "Expander Button Parameters"
#endif
#ifndef S_EXP_DEVICES
#define S_EXP_DEVICES "Expander devices"
#endif
#ifndef S_EXP_CONFIGURE_I2C
#define S_EXP_CONFIGURE_I2C "Configure I2C SDA and SCL on the GPIO page first."
#endif
#ifndef S_EXPANDER_FMT
#define S_EXPANDER_FMT "Expander %u"
#endif
#ifndef S_EXPANDER_DEV_FMT
#define S_EXPANDER_DEV_FMT "Expander %u — %s 0x%02X"
#endif
#ifndef S_I2C_BUS
#define S_I2C_BUS "I2C bus"
#endif
#ifndef S_I2C_ADDRESS
#define S_I2C_ADDRESS "I2C address"
#endif
#ifndef S_SHOW_UNUSED
#define S_SHOW_UNUSED "Show unused pins"
#endif
#ifndef S_SHOW_USED
#define S_SHOW_USED "Show used pins"
#endif
#ifndef S_SHOW_ONLY_UNUSED
#define S_SHOW_ONLY_UNUSED "Show only unused pins"
#endif
#ifndef S_SORT_BY_DEVICE_GROUP
#define S_SORT_BY_DEVICE_GROUP "Sort by device group ascending"
#endif
#ifndef S_DEVICE_GROUP
#define S_DEVICE_GROUP "Device group"
#endif
#ifndef S_ACTIVE_LEVEL
#define S_ACTIVE_LEVEL "Active level"
#endif
#ifndef S_INVERTED
#define S_INVERTED "Inverted"
#endif
#ifndef S_EXP_ROLLER_UP
#define S_EXP_ROLLER_UP "Roller shutter motor UP"
#endif
#ifndef S_EXP_ROLLER_DOWN
#define S_EXP_ROLLER_DOWN "Roller shutter motor DOWN"
#endif
#ifndef S_EXP_ERR_MEMORY
#define S_EXP_ERR_MEMORY "Insufficient memory; expander configuration unchanged"
#endif
#ifndef S_EXP_ERR_HVAC_CH
#define S_EXP_ERR_HVAC_CH "No free expander HVAC channel (120-123); changes discarded"
#endif
#ifndef S_EXP_ERR_NO_CH
#define S_EXP_ERR_NO_CH "No free SUPLA channel for selected function; changes discarded"
#endif
#ifndef S_EXP_ERR_INVALID_DISCARD
#define S_EXP_ERR_INVALID_DISCARD "Invalid value, no free channel or memory; changes discarded"
#endif
#ifndef S_EXP_ERR_NO_I2C2
#define S_EXP_ERR_NO_I2C2 "Second I2C bus is not available in this firmware"
#endif
#ifndef S_EXP_ERR_I2C_G2
#define S_EXP_ERR_I2C_G2 "Assign I2C SDA and SCL group 2 on the GPIO page first"
#endif
#ifndef S_EXP_ERR_I2C_G1
#define S_EXP_ERR_I2C_G1 "Assign I2C SDA and SCL group 1 on the GPIO page first"
#endif
#ifndef S_EXP_ERR_SAME_PINS
#define S_EXP_ERR_SAME_PINS "I2C SDA and SCL must use different GPIO pins"
#endif
#ifndef S_EXP_ERR_INVALID
#define S_EXP_ERR_INVALID "Invalid value, no free SUPLA channel, or insufficient memory"
#endif
#ifndef S_EXP_ERR_ROLLER
#define S_EXP_ERR_ROLLER "Roller shutter group requires one UP and one DOWN output"
#endif
#ifndef S_EXP_ERR_PWM
#define S_EXP_ERR_PWM "PWM group requires RGB and/or Warm with optional Cold"
#endif
#ifndef S_EXP_ERR_IN_USE
#define S_EXP_ERR_IN_USE "Address, pin, group, or SUPLA channel is already in use"
#endif
#ifndef S_EXP_SAVED
#define S_EXP_SAVED "Expander configuration saved. Restart required."
#endif
#ifndef S_EXP_ERR_SAVE
#define S_EXP_ERR_SAVE "Could not save expander configuration"
#endif
#ifndef S_EXP_ERR_TOO_MANY_CHANGES
#define S_EXP_ERR_TOO_MANY_CHANGES "Too many changes. Save fewer pins at a time. No changes have been saved."
#endif
#ifndef S_EJ_INVALID
#define S_EJ_INVALID "Invalid expander JSON"
#endif
#ifndef S_EJ_ADC
#define S_EJ_ADC "Invalid ADC settings"
#endif
#ifndef S_EJ_SYNTAX
#define S_EJ_SYNTAX "Invalid expander JSON syntax"
#endif
#ifndef S_EJ_STRING
#define S_EJ_STRING "Invalid or too long expander JSON string"
#endif
#ifndef S_EJ_UNTERMINATED
#define S_EJ_UNTERMINATED "Unterminated expander JSON string"
#endif
#ifndef S_EJ_UINT
#define S_EJ_UINT "Expander JSON requires an unsigned integer"
#endif
#ifndef S_EJ_RANGE
#define S_EJ_RANGE "Expander JSON integer out of range"
#endif
#ifndef S_EJ_BOOL
#define S_EJ_BOOL "Expander JSON requires true or false"
#endif
#ifndef S_EJ_BUTTON_PARAM
#define S_EJ_BUTTON_PARAM "Unknown expander button parameter"
#endif
#ifndef S_EJ_DUP_FIELD
#define S_EJ_DUP_FIELD "Duplicate expander JSON field"
#endif
#ifndef S_EJ_TRAILING
#define S_EJ_TRAILING "Unexpected data after expander JSON"
#endif
#ifndef S_EJ_PIN_FUNCTION
#define S_EJ_PIN_FUNCTION "Unknown expander pin function"
#endif
#ifndef S_EJ_ACTIVE_LEVEL
#define S_EJ_ACTIVE_LEVEL "Active level must be LOW or HIGH"
#endif
#ifndef S_EJ_STARTUP
#define S_EJ_STARTUP "Invalid expander startup state"
#endif
#ifndef S_EJ_PIN_FIELD
#define S_EJ_PIN_FIELD "Unknown expander pin field"
#endif
#ifndef S_EJ_PIN_LIMIT
#define S_EJ_PIN_LIMIT "Expander pin value exceeds its limit"
#endif
#ifndef S_EJ_PIN_NEEDS
#define S_EJ_PIN_NEEDS "Pin needs pin, function and active_level or flags"
#endif
#ifndef S_EJ_NO_STARTUP
#define S_EJ_NO_STARTUP "Startup is not supported for this pin"
#endif
#ifndef S_EJ_BUTTON_PIN
#define S_EJ_BUTTON_PIN "Button parameters require a button pin"
#endif
#ifndef S_EJ_CONFIG_PIN
#define S_EJ_CONFIG_PIN "Config button requires a button pin"
#endif
#ifndef S_EJ_OUTPUT_STARTUP
#define S_EJ_OUTPUT_STARTUP "Output needs explicit startup state or flags"
#endif
#ifndef S_EJ_TOO_MANY
#define S_EJ_TOO_MANY "Too many expanders"
#endif
#ifndef S_EJ_SLOT
#define S_EJ_SLOT "Expander slot out of range"
#endif
#ifndef S_EJ_DRIVER
#define S_EJ_DRIVER "Expander driver is not supported"
#endif
#ifndef S_EJ_ADDRESS
#define S_EJ_ADDRESS "I2C address must use the form 0x20"
#endif
#ifndef S_EJ_BUS
#define S_EJ_BUS "I2C bus must be 0 or 1"
#endif
#ifndef S_EJ_TOO_MANY_PINS
#define S_EJ_TOO_MANY_PINS "Too many configured expander pins"
#endif
#ifndef S_EJ_FIELD
#define S_EJ_FIELD "Unknown expander field or unsupported I2C bus"
#endif
#ifndef S_EJ_NEEDS
#define S_EJ_NEEDS "Expander needs slot, type, address and pins"
#endif
#ifndef S_EJ_PCF8575
#define S_EJ_PCF8575 "PCF8575 requires SUPLA_PCF8575 in firmware"
#endif
#ifndef S_EJ_PCF8574
#define S_EJ_PCF8574 "PCF8574 requires SUPLA_PCF8574 in firmware"
#endif
#ifndef S_EJ_MCP23017
#define S_EJ_MCP23017 "MCP23017 requires SUPLA_MCP23017 in firmware"
#endif
#ifndef S_EJ_PCA9535
#define S_EJ_PCA9535 "PCA9535 / XL9535 requires SUPLA_PCA9535 in firmware"
#endif
#ifndef S_EJ_PCA9685
#define S_EJ_PCA9685 "PCA9685 requires SUPLA_PCA9685 in firmware"
#endif
#ifndef S_EJ_ADDR_UNAVAILABLE
#define S_EJ_ADDR_UNAVAILABLE "Expander I2C address is unavailable"
#endif
#ifndef S_EJ_DUP_SLOT
#define S_EJ_DUP_SLOT "Duplicate expander slot or I2C address"
#endif
#ifndef S_EJ_NO_DEVICE
#define S_EJ_NO_DEVICE "Expander pin references an unavailable device"
#endif
#ifndef S_EJ_ROLLER
#define S_EJ_ROLLER "Roller outputs require SUPLA_ROLLERSHUTTER in firmware"
#endif
#ifndef S_EJ_FUNCTION_UNAVAILABLE
#define S_EJ_FUNCTION_UNAVAILABLE "Pin function is unavailable for this driver or firmware"
#endif
#ifndef S_EJ_CAPACITY
#define S_EJ_CAPACITY "Pin number exceeds expander capacity"
#endif
#ifndef S_EJ_GROUP_ZERO
#define S_EJ_GROUP_ZERO "Roller or PWM output requires a nonzero group"
#endif
#ifndef S_EJ_DUP_PIN
#define S_EJ_DUP_PIN "Duplicate expander pin"
#endif
#ifndef S_EJ_KEEP_GROUP
#define S_EJ_KEEP_GROUP "Existing grouped output must retain its group"
#endif
#ifndef S_EJ_KEEP_CHANNEL
#define S_EJ_KEEP_CHANNEL "Existing expander channel number must be preserved"
#endif
#ifndef S_EJ_CH_CONFLICT
#define S_EJ_CH_CONFLICT "Expander channel conflicts with another channel"
#endif
#ifndef S_EJ_SHARE_CHANNEL
#define S_EJ_SHARE_CHANNEL "Grouped outputs must share one channel"
#endif
#ifndef S_EJ_DUP_CHANNEL
#define S_EJ_DUP_CHANNEL "Duplicate SUPLA channel number"
#endif
#ifndef S_EJ_NO_CHANNEL
#define S_EJ_NO_CHANNEL "No free SUPLA channel for the expander JSON"
#endif
#ifndef S_EJ_SIZE
#define S_EJ_SIZE "JSON exceeds 8192 data bytes or 32768 formatted bytes, or is empty"
#endif
#ifndef S_EJ_MEMORY
#define S_EJ_MEMORY "Insufficient memory for expander JSON"
#endif
#ifndef S_EJ_NAME_EMPTY
#define S_EJ_NAME_EMPTY "Device name cannot be empty"
#endif
#ifndef S_EJ_GPIO_VALUE
#define S_EJ_GPIO_VALUE "Invalid GPIO template value"
#endif
#ifndef S_EJ_SECTION
#define S_EJ_SECTION "Device configuration section is not supported; nothing imported"
#endif
#ifndef S_EJ_REQUIRES_EXPANDERS
#define S_EJ_REQUIRES_EXPANDERS "JSON profile requires EXPANDERS"
#endif
#ifndef S_EJ_ADC_GPIO
#define S_EJ_ADC_GPIO "Invalid ADC GPIO assignments"
#endif
#ifndef S_EJ_GPIO_MEMORY
#define S_EJ_GPIO_MEMORY "Insufficient memory for GPIO template"
#endif
#ifndef S_EJ_OVERLAP
#define S_EJ_OVERLAP "Expander channel overlaps a GPIO channel range"
#endif
#ifndef S_EJ_PAIRS
#define S_EJ_PAIRS "Invalid expander pairs, groups or channel configuration"
#endif
#ifndef S_EJ_STORAGE
#define S_EJ_STORAGE "Configuration storage unavailable"
#endif
#ifndef S_EJ_SAVE
#define S_EJ_SAVE "Could not save expander JSON"
#endif
#ifndef S_EJ_ADC_SAVE
#define S_EJ_ADC_SAVE "ADC save failed; expander data may already be saved"
#endif
#ifndef S_EJ_GPIO_SAVE
#define S_EJ_GPIO_SAVE "GPIO save failed; expander data may already be saved"
#endif
#ifndef S_EJ_NAME_SAVE
#define S_EJ_NAME_SAVE "Device name save failed; other sections may already be saved"
#endif
#ifndef S_EJ_SAVED
#define S_EJ_SAVED "Expander JSON saved. Restart required."
#endif
#ifndef S_EJ_CURRENT
#define S_EJ_CURRENT "Current Expander JSON"
#endif
#ifndef S_EJ_PASTE_HINT
#define S_EJ_PASTE_HINT "Paste this JSON into Template Import."
#endif

#ifndef S_WOL_DEFAULT_CAPTION
#define S_WOL_DEFAULT_CAPTION "Wake computer"
#endif
#ifndef S_WOL_MAC
#define S_WOL_MAC "Computer MAC address"
#endif
#ifndef S_WOL_HINT
#define S_WOL_HINT "Enter a MAC address such as 00:11:22:33:44:55. Leave it empty to disable Wake-on-LAN."
#endif
#ifndef S_WOL_SAVE_FAILED
#define S_WOL_SAVE_FAILED "Could not save Wake-on-LAN. Check the MAC address, name (up to 23 bytes) and available SUPLA channels."
#endif

// Virtual relays
#ifndef S_VR_TITLE
#define S_VR_TITLE "Virtual Relays"
#endif
#ifndef S_VR_UNAVAILABLE
#define S_VR_UNAVAILABLE "Virtual relay configuration unavailable: invalid data, channel conflict or insufficient RAM."
#endif
#ifndef S_VR_COUNT
#define S_VR_COUNT "Number of virtual relays"
#endif
#ifndef S_VR_ITEM_FMT
#define S_VR_ITEM_FMT "Virtual relay (channel %u)"
#endif
#ifndef S_VR_RESTART_HINT
#define S_VR_RESTART_HINT "Changes require a restart after saving."
#endif
#ifndef S_VR_ERR_SETTING
#define S_VR_ERR_SETTING "Invalid virtual relay setting"
#endif
#ifndef S_VR_ERR_RAM
#define S_VR_ERR_RAM "Not enough RAM for virtual relay configuration"
#endif
#ifndef S_VR_ERR_NO_CH
#define S_VR_ERR_NO_CH "No free SUPLA channels for virtual relays"
#endif
#ifndef S_VR_ERR_CH
#define S_VR_ERR_CH "Invalid virtual relay channel"
#endif
#ifndef S_VR_ERR_SAVE
#define S_VR_ERR_SAVE "Virtual relay save failed. Restart to reload configuration."
#endif
#ifndef S_VR_ERR_READ
#define S_VR_ERR_READ "Virtual relay configuration read failed. Restart to reload configuration."
#endif
#ifndef S_VR_SAVED
#define S_VR_SAVED "Virtual relay configuration saved. Restart required."
#endif

// Display settings
#ifndef S_SCREENS
#define S_SCREENS "Screens"
#endif
#ifndef S_DISPLAY_TYPE
#define S_DISPLAY_TYPE "Display type"
#endif
#ifndef S_BACKLIGHT_TIME
#define S_BACKLIGHT_TIME "Backlight time (s)"
#endif
#ifndef S_TFT_IDLE_BRIGHTNESS
#define S_TFT_IDLE_BRIGHTNESS "Idle brightness [%]"
#endif
#ifndef S_TFT_INVERT_COLORS
#define S_TFT_INVERT_COLORS "Invert colors"
#endif
#ifndef S_TFT_BRIGHTNESS
#define S_TFT_BRIGHTNESS "Brightness [%]"
#endif
#ifndef S_TFT_IDLE_HINT
#define S_TFT_IDLE_HINT "0% turns the backlight off; a higher value dims the screen."
#endif
#ifndef S_TFT_SCREEN_NUMBER
#define S_TFT_SCREEN_NUMBER "Show screen number"
#endif
#ifndef S_SCREEN_TIME
#define S_SCREEN_TIME "Screen time (s)"
#endif
#ifndef S_CHANNEL_VIEW
#define S_CHANNEL_VIEW "Channel view"
#endif
#ifndef S_DETAILED
#define S_DETAILED "Detailed"
#endif
#ifndef S_OVERVIEW
#define S_OVERVIEW "Overview"
#endif
#ifndef S_SHOW
#define S_SHOW "Show"
#endif
#ifndef S_HIDE
#define S_HIDE "Hide"
#endif
#ifndef S_SCREEN
#define S_SCREEN "Screen"
#endif
#ifndef S_CHANNEL_WORD
#define S_CHANNEL_WORD "Channel"
#endif
#ifndef S_NETWORK
#define S_NETWORK "Network"
#endif
#ifndef S_OUTPUTS
#define S_OUTPUTS "Outputs"
#endif
#ifndef S_INPUTS
#define S_INPUTS "Inputs"
#endif
#ifndef S_BUTTON_LC
#define S_BUTTON_LC "button"
#endif
#ifndef S_ORIENTATION
#define S_ORIENTATION "Orientation"
#endif
#ifndef S_PORTRAIT
#define S_PORTRAIT "Portrait"
#endif
#ifndef S_LANDSCAPE
#define S_LANDSCAPE "Landscape"
#endif
#ifndef S_PORTRAIT_INV
#define S_PORTRAIT_INV "Portrait inverted"
#endif
#ifndef S_LANDSCAPE_INV
#define S_LANDSCAPE_INV "Landscape inverted"
#endif
#ifndef S_LAYOUT
#define S_LAYOUT "Layout"
#endif
#ifndef S_TILES_1
#define S_TILES_1 "1 large tile"
#endif
#ifndef S_TILES_2
#define S_TILES_2 "2 tiles - stacked"
#endif
#ifndef S_TILES_4
#define S_TILES_4 "4 tiles - 2 x 2"
#endif
#ifndef S_TILES_8
#define S_TILES_8 "List - 8 rows"
#endif
#ifndef S_TFT_TOUCH_CS
#define S_TFT_TOUCH_CS "Touch CS"
#endif
#ifndef S_TFT_TOUCH_IRQ
#define S_TFT_TOUCH_IRQ "Touch IRQ"
#endif
#ifndef S_TOUCH
#define S_TOUCH "Touch"
#endif
#ifndef S_ENABLE_TOUCH
#define S_ENABLE_TOUCH "Enable touch"
#endif
#ifndef S_TOUCH_INVERTED
#define S_TOUCH_INVERTED "Rotate touch by 180 degrees"
#endif
#ifndef S_TOUCH_SWIPE
#define S_TOUCH_SWIPE "Swipe navigation"
#define S_TFT_WIRING                  "TFT + XPT2046: assign signals in GPIO Parameters. Touch uses SPI MISO, a separate Touch CS and optional Touch IRQ. For a shared bus leave Touch MOSI/SCK unassigned. CYD v3: Touch MOSI=32, Touch SCK=25, SPI MISO=39, Touch CS=33, Touch IRQ=36; TFT BL=21, TFT RST unassigned."
#endif
#ifndef S_TOUCH_DIAGNOSTICS
#define S_TOUCH_DIAGNOSTICS "Touch diagnostics"
#endif
#ifndef S_TOUCH_DIAGNOSTICS_HINT
#define S_TOUCH_DIAGNOSTICS_HINT "Touch the screen and refresh the readings. Compare the raw coordinates, screen position and action."
#endif
#ifndef S_TOUCH_DIAGNOSTICS_REFRESH
#define S_TOUCH_DIAGNOSTICS_REFRESH "Refresh readings"
#endif
#ifndef S_TOUCH_DIAGNOSTICS_RAW
#define S_TOUCH_DIAGNOSTICS_RAW "Raw X / Y / pressure"
#endif
#ifndef S_TOUCH_DIAGNOSTICS_POSITION
#define S_TOUCH_DIAGNOSTICS_POSITION "Screen position"
#endif
#ifndef S_TOUCH_DIAGNOSTICS_EVENT
#define S_TOUCH_DIAGNOSTICS_EVENT "Last event"
#endif
#ifndef S_TOUCH_DIAGNOSTICS_ACTION
#define S_TOUCH_DIAGNOSTICS_ACTION "Last action"
#endif
#ifndef S_TOUCH_DIAGNOSTICS_AGE
#define S_TOUCH_DIAGNOSTICS_AGE "Time since last sample"
#endif
#ifndef S_TOUCH_DIAGNOSTICS_CALIBRATION
#define S_TOUCH_DIAGNOSTICS_CALIBRATION "Axis mapping"
#endif
#ifndef S_TOUCH_DIAGNOSTICS_TARGETS
#define S_TOUCH_DIAGNOSTICS_TARGETS "Button areas"
#endif
#ifndef S_TOUCH_DIAGNOSTICS_ERROR
#define S_TOUCH_DIAGNOSTICS_ERROR "Could not refresh touch diagnostics."
#endif
#ifndef S_CLOCK
#define S_CLOCK "Clock"
#endif
#ifndef S_TILE
#define S_TILE "Tile"
#endif
#ifndef S_TOP_BAR
#define S_TOP_BAR "Fixed top bar"
#endif
#ifndef S_CONN_INDICATOR
#define S_CONN_INDICATOR "Connection indicator"
#endif
#ifndef S_SHOW_CONN_STATUS
#define S_SHOW_CONN_STATUS "Show Wi-Fi / SUPLA status"
#endif
#ifndef S_TFT_GPIO_HINT
#define S_TFT_GPIO_HINT "GPIO: SPI MOSI/SCK, TFT CS/DC/RST. BL: only for ESP32 backlight control; otherwise power separately."
#endif
#ifndef S_SCREEN_ORDER
#define S_SCREEN_ORDER "Screen order"
#endif
#ifndef S_SCREEN_ORDER_HINT
#define S_SCREEN_ORDER_HINT "Enter screen numbers separated by commas, e.g. 3,1,2. Unlisted screens follow in their default order. Clock tile: 11. Leave empty for default order."
#endif

#ifndef S_NAME
#define S_NAME "Name"
#endif

#ifndef S_ENERGY
#define S_ENERGY "Energy"
#endif

#ifndef S_CUSTOM
#define S_CUSTOM "Custom"
#endif

#ifndef S_EMPTY_TILE
#define S_EMPTY_TILE "Empty"
#endif

#ifndef S_VISIBILITY
#define S_VISIBILITY "Visibility"
#endif

#ifndef S_MOVE_UP
#define S_MOVE_UP "Up"
#endif

#ifndef S_MOVE_DOWN
#define S_MOVE_DOWN "Down"
#endif

#ifndef S_PAGE
#define S_PAGE "Page"
#endif

#ifndef S_PAGES
#define S_PAGES "Pages"
#endif

#ifndef S_ADD_PAGE
#define S_ADD_PAGE "Add page"
#endif

#ifndef S_TILES
#define S_TILES "Tiles"
#endif

#ifndef S_TFT_PAGES_HINT
#define S_TFT_PAGES_HINT "Up to 32 pages and 32 assigned tiles (including hidden pages). Names: up to 24 characters."
#endif

#ifndef S_TFT_LEGACY_HINT
#define S_TFT_LEGACY_HINT "Saving pages replaces the previous layout."
#endif

#ifndef S_TFT_LAYOUT_HINT
#define S_TFT_LAYOUT_HINT "Set each page layout below. Clock is a tile source."
#endif

#ifndef S_TFT_TILE_LIMIT
#define S_TFT_TILE_LIMIT "Maximum 32 assigned tiles, including hidden pages."
#endif

#ifndef S_TFT_BINARY_ICON
#define S_TFT_BINARY_ICON "Binary channel icon"
#define S_TFT_BINARY_ICON_CONTACT "Contact (default)"
#define S_TFT_BINARY_ICON_DOOR "Door"
#define S_TFT_BINARY_ICON_WINDOW "Window"
#define S_TFT_BINARY_ICON_BELL "Bell"
#define S_TFT_BINARY_ICON_MAILBOX "Mailbox"
#endif

#ifndef S_MENU
#define S_MENU "Menu"
#endif

#ifndef S_EXIT
#define S_EXIT "Exit"
#endif

#ifndef S_MANUAL
#define S_MANUAL "Manual"
#endif

#ifndef S_PROGRAM
#define S_PROGRAM "Program"
#endif

#ifndef S_TURN_OFF_CONFIRM
#define S_TURN_OFF_CONFIRM "Turn off?"
#endif

#ifndef S_SAVE_FAILED
#define S_SAVE_FAILED "Save failed"
#endif

#ifndef S_SELECT
#define S_SELECT "Select"
#endif

#ifndef S_NO_DATA
#define S_NO_DATA "No data"
#endif

#ifndef S_ON
#define S_ON "ON"
#endif

#ifndef S_OFF
#define S_OFF "OFF"
#endif

#ifndef S_ACTIVE
#define S_ACTIVE "Active"
#endif

#ifndef S_INACTIVE
#define S_INACTIVE "Inactive"
#endif

#ifndef S_SUPLAN
#define S_SUPLAN "SupLAN"
#endif
#ifndef S_SL_HINT
#define S_SL_HINT "Links to channels of other devices in the local network, without the server and Internet. The \"via server\" mode reads the channel through the server connection, so it also works with a device in another location or a virtual channel. ChannelId is the global channel ID from Cloud, not the channel number on the device. Approve the access request in Cloud. Changes require a restart."
#endif
#ifndef S_SL_LINK_FMT
#define S_SL_LINK_FMT "Link %u"
#endif
#ifndef S_SL_MODE
#define S_SL_MODE "Mode"
#endif
#ifndef S_SL_MODE_OFF
#define S_SL_MODE_OFF "Disabled"
#endif
#ifndef S_SL_MODE_TEMP
#define S_SL_MODE_TEMP "Remote temperature → local relay"
#endif
#ifndef S_SL_MODE_SERVER_TEMP
#define S_SL_MODE_SERVER_TEMP "Temperature via server → local relay"
#endif
#ifndef S_SL_MODE_ACTION
#define S_SL_MODE_ACTION "Remote action (click) → toggle local relay"
#endif
#ifndef S_SL_MODE_RELAY
#define S_SL_MODE_RELAY "Local relay → remote relay"
#endif
#ifndef S_SL_CHANNEL_ID
#define S_SL_CHANNEL_ID "Remote ChannelId"
#endif
#ifndef S_SL_LOCAL_RELAY
#define S_SL_LOCAL_RELAY "Local relay (channel)"
#endif
#ifndef S_SL_ON_BELOW
#define S_SL_ON_BELOW "Turn on below (°C)"
#endif
#ifndef S_SL_OFF_ABOVE
#define S_SL_OFF_ABOVE "Turn off above (°C)"
#endif
#ifndef S_SL_SAVED
#define S_SL_SAVED "SupLAN settings saved."
#endif
#ifndef S_SL_INVALID
#define S_SL_INVALID "SupLAN: check the channel ID, relay and temperature limits."
#endif
#ifndef S_SL_SAVE_FAILED
#define S_SL_SAVE_FAILED "SupLAN: could not save the configuration."
#endif

// Zigbee gateway
#ifndef S_ZB_ADD_TO_SUPLA
#define S_ZB_ADD_TO_SUPLA "Add to SUPLA"
#endif
#ifndef S_ZB_APPLY_PROFILE
#define S_ZB_APPLY_PROFILE "Apply profile"
#endif
#ifndef S_ZB_APPLY_SAVED
#define S_ZB_APPLY_SAVED "Apply saved profile"
#endif
#ifndef S_ZB_AVAILABLE_SOURCES
#define S_ZB_AVAILABLE_SOURCES "Available sources"
#endif
#ifndef S_ZB_BATTERY
#define S_ZB_BATTERY "Battery"
#endif
#ifndef S_ZB_BATTERY_DECLARED
#define S_ZB_BATTERY_DECLARED "Declared only"
#endif
#ifndef S_ZB_BATTERY_INVALID
#define S_ZB_BATTERY_INVALID "Battery: invalid ZCL value"
#endif
#ifndef S_ZB_BATTERY_WAIT
#define S_ZB_BATTERY_WAIT "Awaiting a valid standard reading; no value confirmed."
#endif
#ifndef S_ZB_BATTERY_WAKE
#define S_ZB_BATTERY_WAKE "cluster declared; press a button to wake the device for a battery read"
#endif
#ifndef S_ZB_BUTTON
#define S_ZB_BUTTON "Button"
#endif
#ifndef S_ZB_BUTTON_CHANNELS
#define S_ZB_BUTTON_CHANNELS "Each button gets its own SUPLA ActionTrigger channel. Existing buttons keep their SUPLA channel numbers."
#endif
#ifndef S_ZB_CANCEL
#define S_ZB_CANCEL "Cancel"
#endif
#ifndef S_ZB_CHOOSE_FUNCTION
#define S_ZB_CHOOSE_FUNCTION "Choose channel function"
#endif
#ifndef S_ZB_CLICK
#define S_ZB_CLICK "Click"
#endif
#ifndef S_ZB_CONFIGURE
#define S_ZB_CONFIGURE "Configure manually"
#endif
#ifndef S_ZB_CONFIG_BUTTONS
#define S_ZB_CONFIG_BUTTONS "Configure buttons"
#endif
#ifndef S_ZB_CONFIG_RELAY
#define S_ZB_CONFIG_RELAY "Configure Relay / Socket"
#endif
#ifndef S_ZB_COPY_DIAGNOSTICS
#define S_ZB_COPY_DIAGNOSTICS "Copy diagnostics"
#endif
#ifndef S_ZB_DESCRIBED_ENDPOINT
#define S_ZB_DESCRIBED_ENDPOINT "Endpoint described by interview."
#endif
#ifndef S_ZB_DETAILS
#define S_ZB_DETAILS "Zigbee details"
#endif
#ifndef S_ZB_DOUBLE
#define S_ZB_DOUBLE "Double"
#endif
#ifndef S_ZB_DOUBLE_CLICK
#define S_ZB_DOUBLE_CLICK "Double click"
#endif
#ifndef S_ZB_FINISH
#define S_ZB_FINISH "Finish"
#endif
#ifndef S_ZB_FORGET
#define S_ZB_FORGET "Forget from list"
#endif
#ifndef S_ZB_HOLD
#define S_ZB_HOLD "Hold"
#endif
#ifndef S_ZB_IMPORT
#define S_ZB_IMPORT "Import profile"
#endif
#ifndef S_ZB_INTERVIEW_COUNT
#define S_ZB_INTERVIEW_COUNT "Interview: %s; locally listed endpoints: %u%s"
#endif
#ifndef S_ZB_INTERVIEW_FAILED
#define S_ZB_INTERVIEW_FAILED "Could not retry Zigbee interview"
#endif
#ifndef S_ZB_INTERVIEW_QUEUED
#define S_ZB_INTERVIEW_QUEUED "Zigbee interview queued"
#endif
#ifndef S_ZB_INTERVIEW_RETRY
#define S_ZB_INTERVIEW_RETRY "Retry interview"
#endif
#ifndef S_ZB_LAST_COMMAND
#define S_ZB_LAST_COMMAND "Last command from this device"
#endif
#ifndef S_ZB_LAST_DEVICE
#define S_ZB_LAST_DEVICE "Last discovered device"
#endif
#ifndef S_ZB_LEARN_ACTIONS
#define S_ZB_LEARN_ACTIONS "Learn actions"
#endif
#ifndef S_ZB_LEARN_BUTTONS
#define S_ZB_LEARN_BUTTONS "Learn buttons"
#endif
#ifndef S_ZB_LOCAL_CONTROL
#define S_ZB_LOCAL_CONTROL "Local control"
#endif
#ifndef S_ZB_MAPPING_DIAGNOSTICS
#define S_ZB_MAPPING_DIAGNOSTICS "Saved mapping diagnostics"
#endif
#ifndef S_ZB_MODEL_MATCH
#define S_ZB_MODEL_MATCH "Manufacturer and model match"
#endif
#ifndef S_ZB_MODEL_MISMATCH
#define S_ZB_MODEL_MISMATCH "Different manufacturer or model"
#endif
#ifndef S_ZB_MODEL_PROFILE_FAILED
#define S_ZB_MODEL_PROFILE_FAILED "Channels configured, but the model profile could not be saved"
#endif
#ifndef S_ZB_NETWORK
#define S_ZB_NETWORK "Zigbee network and pairing"
#endif
#ifndef S_ZB_NETWORK_INTERVIEW
#define S_ZB_NETWORK_INTERVIEW "Network and interview"
#endif
#ifndef S_ZB_OBSERVED_ENDPOINT
#define S_ZB_OBSERVED_ENDPOINT "Endpoint observed in events; descriptor not available locally."
#endif
#ifndef S_ZB_OBSERVED_EVENTS
#define S_ZB_OBSERVED_EVENTS "Observed button events"
#endif
#ifndef S_ZB_PAIR
#define S_ZB_PAIR "Pair new device (180 s)"
#endif
#ifndef S_ZB_PAIR_CLOSED
#define S_ZB_PAIR_CLOSED "Pairing is closed."
#endif
#ifndef S_ZB_PAIR_EMPTY
#define S_ZB_PAIR_EMPTY "No device detected during this pairing window."
#endif
#ifndef S_ZB_PAIR_FOUND
#define S_ZB_PAIR_FOUND "Device detected. Check Last discovered device."
#endif
#ifndef S_ZB_PAIR_HELP
#define S_ZB_PAIR_HELP "Pairing unavailable: Zigbee coordinator is not running. Connect Wi-Fi in normal mode and refresh this page. If the problem persists, check the device log for the coordinator startup error."
#endif
#ifndef S_ZB_PAIR_OPEN
#define S_ZB_PAIR_OPEN "Pairing is open."
#endif
#ifndef S_ZB_PAIR_STARTED
#define S_ZB_PAIR_STARTED "Zigbee pairing open for 180 seconds"
#endif
#ifndef S_ZB_PAIR_TROUBLE
#define S_ZB_PAIR_TROUBLE "Device does not pair?"
#endif
#ifndef S_ZB_PAIR_TROUBLE_1
#define S_ZB_PAIR_TROUBLE_1 "Open pairing, then put the sensor into pairing mode within 180 seconds. "
#endif
#ifndef S_ZB_PAIR_TROUBLE_2
#define S_ZB_PAIR_TROUBLE_2 "Wake battery sensors to check the device list. "
#endif
#ifndef S_ZB_PAIR_UNAVAILABLE
#define S_ZB_PAIR_UNAVAILABLE "Pairing unavailable: Zigbee coordinator is not running"
#endif
#ifndef S_ZB_PAIR_WAIT
#define S_ZB_PAIR_WAIT "Waiting for device..."
#endif
#ifndef S_ZB_PRESET_CONFLICT
#define S_ZB_PRESET_CONFLICT "Received events differ from this preset. Use Learn actions or choose a saved profile."
#endif
#ifndef S_ZB_APPLY_PRESET
#define S_ZB_APPLY_PRESET "Apply ready-made profile"
#endif
#ifndef S_ZB_PROFILE_APPLIED
#define S_ZB_PROFILE_APPLIED "Button profile applied"
#endif
#ifndef S_ZB_PROFILE_APPLY_FAILED
#define S_ZB_PROFILE_APPLY_FAILED "Button profile changed, conflicts with a channel, or could not be applied"
#endif
#ifndef S_ZB_PROFILE_COMPARISON
#define S_ZB_PROFILE_COMPARISON ". Matching events: %u/%u endpoints. Different events: %u."
#endif
#ifndef S_ZB_PROFILE_INVALID
#define S_ZB_PROFILE_INVALID "Invalid button profile or channel configuration"
#endif
#ifndef S_ZB_PROFILE_SAVED
#define S_ZB_PROFILE_SAVED "Learned button profile saved"
#endif
#ifndef S_ZB_PROFILE_SAVE_FAILED
#define S_ZB_PROFILE_SAVE_FAILED "No learned buttons to save or profile storage is full"
#endif
#ifndef S_ZB_RAW_DATA
#define S_ZB_RAW_DATA "Advanced / Raw Zigbee data"
#endif
#ifndef S_ZB_RAW_TUYA
#define S_ZB_RAW_TUYA "Received values (raw Tuya DPs)"
#endif
#ifndef S_ZB_RELAY_SOCKET
#define S_ZB_RELAY_SOCKET "Relay / Socket"
#endif
#ifndef S_ZB_RELAY_PRESET_MATCH
#define S_ZB_RELAY_PRESET_MATCH "Meter setting selected from configured devices of the same model."
#endif
#ifndef S_ZB_RELAY_PRESET_CONFLICT
#define S_ZB_RELAY_PRESET_CONFLICT "Configured devices of the same model use different meter settings. Choose a setting below."
#endif
#ifndef S_ZB_SAVED_FOR
#define S_ZB_SAVED_FOR "Saved profile for "
#endif
#ifndef S_ZB_SAVE_ADD
#define S_ZB_SAVE_ADD "Save and add to SUPLA"
#endif
#ifndef S_ZB_SAVE_LOCAL
#define S_ZB_SAVE_LOCAL "Save local control"
#endif
#ifndef S_ZB_SAVE_MODEL_PROFILE
#define S_ZB_SAVE_MODEL_PROFILE "Save learned buttons as model profile"
#endif
#ifndef S_ZB_SINGLE
#define S_ZB_SINGLE "Single"
#endif
#ifndef S_ZB_STEP_CONFIG
#define S_ZB_STEP_CONFIG "Step 2: Channel configuration"
#endif
#ifndef S_ZB_STEP_FUNCTION
#define S_ZB_STEP_FUNCTION "Step 1: Channel function"
#endif
#ifndef S_ZB_STOP_LEARNING
#define S_ZB_STOP_LEARNING "Stop learning"
#endif
#ifndef S_ZB_STOP_PAIR
#define S_ZB_STOP_PAIR "End pairing"
#endif
#ifndef S_ZB_SUGGESTED_FROM
#define S_ZB_SUGGESTED_FROM "Suggested from configured device: "
#endif
#ifndef S_ZB_SUGGESTED_SOURCES
#define S_ZB_SUGGESTED_SOURCES "Suggested sources"
#endif
#ifndef S_ZB_SUPLA_CHANNELS
#define S_ZB_SUPLA_CHANNELS "SUPLA channels"
#endif
#ifndef S_ZB_TIME_LEFT
#define S_ZB_TIME_LEFT "Time remaining: "
#endif
#ifndef S_ZB_TOTAL_UNKNOWN
#define S_ZB_TOTAL_UNKNOWN "; total endpoint count unknown"
#endif
#ifndef S_ZB_UNADDED_DEVICES
#define S_ZB_UNADDED_DEVICES "Zigbee network devices not added to SUPLA"
#endif
#ifndef S_ZB_ZCL_DIAGNOSTICS
#define S_ZB_ZCL_DIAGNOSTICS "ZCL attribute diagnostics (raw)"
#endif
#ifndef S_ZB_ACTION_TRIGGER_SAVED
#define S_ZB_ACTION_TRIGGER_SAVED "Saved. Restart the gateway to apply the ActionTrigger channel."
#endif
#ifndef S_ZB_ADDITIONAL_CHANNEL
#define S_ZB_ADDITIONAL_CHANNEL "Additional channel (optional)"
#endif
#ifndef S_ZB_ADD_RELAY
#define S_ZB_ADD_RELAY "Add Relay / Socket"
#endif
#ifndef S_ZB_ADVANCED_PATTERN
#define S_ZB_ADVANCED_PATTERN "Advanced / Observed pattern"
#endif
#ifndef S_ZB_CHANNEL
#define S_ZB_CHANNEL "Channel %u"
#endif
#ifndef S_ZB_CHANNEL_ADDED
#define S_ZB_CHANNEL_ADDED "Zigbee device added. Restart required."
#endif
#ifndef S_ZB_CHANNEL_ADD_FAILED
#define S_ZB_CHANNEL_ADD_FAILED "Could not add Zigbee device or no free SUPLA channel"
#endif
#ifndef S_ZB_CHANNEL_REMOVED
#define S_ZB_CHANNEL_REMOVED "Zigbee channel removed. Restart required."
#endif
#ifndef S_ZB_CHANNEL_REMOVE_FAILED
#define S_ZB_CHANNEL_REMOVE_FAILED "Could not remove Zigbee device"
#endif
#ifndef S_ZB_COPIED
#define S_ZB_COPIED "Copied"
#endif
#ifndef S_ZB_COPY_FAILED
#define S_ZB_COPY_FAILED "Copy failed"
#endif
#ifndef S_ZB_DEVICE_DETAILS_INTRO
#define S_ZB_DEVICE_DETAILS_INTRO "Details and profile setup for one device."
#endif
#ifndef S_ZB_DEVICE_FORGET_FAILED
#define S_ZB_DEVICE_FORGET_FAILED "Could not forget Zigbee device"
#endif
#ifndef S_ZB_DEVICE_FORGOTTEN
#define S_ZB_DEVICE_FORGOTTEN "Zigbee device removed from saved list"
#endif
#ifndef S_ZB_DOUBLE_PRESS
#define S_ZB_DOUBLE_PRESS "Double press"
#endif
#ifndef S_ZB_MAPPING_SAVE_FAILED
#define S_ZB_MAPPING_SAVE_FAILED "Invalid mapping or no free SUPLA channel"
#endif
#ifndef S_ZB_MEASUREMENTS
#define S_ZB_MEASUREMENTS "Measurements and sources"
#endif
#ifndef S_ZB_PAIR_REQUEST_FAILED
#define S_ZB_PAIR_REQUEST_FAILED "Pairing request failed"
#endif
#ifndef S_ZB_PAIR_TROUBLE_RESET
#define S_ZB_PAIR_TROUBLE_RESET "If it was joined to another Zigbee network, reset it according to its instructions. "
#endif
#ifndef S_ZB_PAIR_TROUBLE_RETRY
#define S_ZB_PAIR_TROUBLE_RETRY "If the device appears there but has no SUPLA channel, open its details or retry the interview."
#endif
#ifndef S_ZB_PRESS_TO_SEND
#define S_ZB_PRESS_TO_SEND "Press the button to send an action"
#endif
#ifndef S_ZB_PROFILE_CHANNEL_SAVED
#define S_ZB_PROFILE_CHANNEL_SAVED "Zigbee profile saved. Add more devices or restart the gateway."
#endif
#ifndef S_ZB_REFRESH_FAILED
#define S_ZB_REFRESH_FAILED "Automatic refresh failed. Retrying..."
#endif
#ifndef S_ZB_REFRESH_STATUS
#define S_ZB_REFRESH_STATUS "Page data refreshed: "
#endif
#ifndef S_ZB_REFRESH_READING
#define S_ZB_REFRESH_READING "Refresh readings"
#endif
#ifndef S_ZB_READING_REFRESHED
#define S_ZB_READING_REFRESHED "Readings refreshed."
#endif
#ifndef S_ZB_READING_REFRESH_ERROR
#define S_ZB_READING_REFRESH_ERROR "Could not refresh the readings."
#endif
#ifndef S_ZB_REFRESH_WAIT
#define S_ZB_REFRESH_WAIT "Page data refresh: waiting..."
#endif
#ifndef S_ZB_REMOVE_CONFIRM
#define S_ZB_REMOVE_CONFIRM "Remove this device?"
#endif
#ifndef S_ZB_REMOVE_DEVICE
#define S_ZB_REMOVE_DEVICE "Remove device"
#endif
#ifndef S_ZB_SINGLE_CLICK
#define S_ZB_SINGLE_CLICK "Single click"
#endif
#ifndef S_ZB_SINGLE_PRESS
#define S_ZB_SINGLE_PRESS "Single press"
#endif
#ifndef S_ZB_VERIFY_MAPPING
#define S_ZB_VERIFY_MAPPING "I verified the mapping for this device"
#endif
#ifndef S_ZB_WAIT_REPORT
#define S_ZB_WAIT_REPORT "Waiting for report"
#endif
#ifndef S_ZB_PORTABLE_TITLE
#define S_ZB_PORTABLE_TITLE "Transfer Zigbee profiles"
#endif
#ifndef S_ZB_PORTABLE_HELP
#define S_ZB_PORTABLE_HELP "Download the profile file and import it on the other gateway, then pair the devices there."
#endif
#ifndef S_ZB_PORTABLE_EXPORT
#define S_ZB_PORTABLE_EXPORT "Export all Zigbee profiles"
#endif
#ifndef S_ZB_PORTABLE_IMPORT
#define S_ZB_PORTABLE_IMPORT "Choose a Zigbee profile file"
#endif
#ifndef S_ZB_PORTABLE_DOWNLOAD
#define S_ZB_PORTABLE_DOWNLOAD "Download zigbee-profiles.json"
#endif
#ifndef S_ZB_PORTABLE_FILE_INVALID
#define S_ZB_PORTABLE_FILE_INVALID "Invalid profile file or size limit exceeded."
#endif
#ifndef S_ZB_PORTABLE_EMPTY
#define S_ZB_PORTABLE_EMPTY "No portable profiles available, or the bundle exceeds the size limit."
#endif
#ifndef S_ZB_PORTABLE_IMPORTED
#define S_ZB_PORTABLE_IMPORTED "Zigbee profiles imported. Restart the gateway to load sensor profiles."
#endif
#ifndef S_ZB_PORTABLE_INVALID
#define S_ZB_PORTABLE_INVALID "Invalid Zigbee profile bundle or storage write failed."
#endif
#ifndef S_ZB_ACTIVE
#define S_ZB_ACTIVE "Active"
#endif
#ifndef S_ZB_ACTUAL_STATE
#define S_ZB_ACTUAL_STATE "The gateway reads the actual On/Off state. Timed switching is not supported."
#endif
#ifndef S_ZB_ADD_LIGHT
#define S_ZB_ADD_LIGHT "Add RGB + CCT"
#endif
#ifndef S_ZB_ADD_RECOGNIZED
#define S_ZB_ADD_RECOGNIZED "Profile recognized. Add this device to SUPLA:"
#endif
#ifndef S_ZB_ADD_TRIGGER
#define S_ZB_ADD_TRIGGER "Add ActionTrigger"
#endif
#ifndef S_ZB_ADVANCED
#define S_ZB_ADVANCED "Advanced"
#endif
#ifndef S_ZB_ALREADY_ADDED
#define S_ZB_ALREADY_ADDED "Already configured in SUPLA."
#endif
#ifndef S_ZB_ASSIGNED_TO
#define S_ZB_ASSIGNED_TO "Assigned to: "
#endif
#ifndef S_ZB_ATTRIBUTE_QUEUED
#define S_ZB_ATTRIBUTE_QUEUED "Attribute read queued. Result is included in Copy diagnostics."
#endif
#ifndef S_ZB_SOURCES_RECEIVED
#define S_ZB_SOURCES_RECEIVED "Detected sources with readings"
#endif
#ifndef S_ZB_BINARY_ACTIVE
#define S_ZB_BINARY_ACTIVE "Binary source: active"
#endif
#ifndef S_ZB_BINARY_FUNCTION_FAILED
#define S_ZB_BINARY_FUNCTION_FAILED "Could not save VirtualBinary function"
#endif
#ifndef S_ZB_BINARY_FUNCTION_SAVED
#define S_ZB_BINARY_FUNCTION_SAVED "VirtualBinary function saved. Restart Zigbee gateway to apply it."
#endif
#ifndef S_ZB_BINARY_INACTIVE
#define S_ZB_BINARY_INACTIVE "Binary source: inactive"
#endif
#ifndef S_ZB_BUILTIN_DEF
#define S_ZB_BUILTIN_DEF "built-in device definition"
#endif
#ifndef S_ZB_BUTTON_PER_CHANNEL
#define S_ZB_BUTTON_PER_CHANNEL "Each configured physical button gets its own ActionTrigger channel."
#endif
#ifndef S_ZB_CANDIDATE_EXPIRED
#define S_ZB_CANDIDATE_EXPIRED "Candidate expired. Refresh and select an observed command."
#endif
#ifndef S_ZB_CHOOSE_LEARN
#define S_ZB_CHOOSE_LEARN "Choose an action to learn:"
#endif
#ifndef S_ZB_CLUSTER_MAP
#define S_ZB_CLUSTER_MAP "cluster declared, channel mapping required"
#endif
#ifndef S_ZB_COMMAND_AGE
#define S_ZB_COMMAND_AGE "Last received: %lu s ago"
#endif
#ifndef S_ZB_COMMAND_COUNT
#define S_ZB_COMMAND_COUNT "Received: %u time(s)"
#endif
#ifndef S_ZB_CONFIRMED_ZCL
#define S_ZB_CONFIRMED_ZCL "confirmed by ZCL value"
#endif
#ifndef S_ZB_CONFIRM_AS
#define S_ZB_CONFIRM_AS "Confirm as %s"
#endif
#ifndef S_ZB_CONFIRM_BELOW
#define S_ZB_CONFIRM_BELOW "Confirm the received command below."
#endif
#ifndef S_ZB_CONFIRM_RAM
#define S_ZB_CONFIRM_RAM "Confirm assigns in RAM; Save stores changes."
#endif
#ifndef S_ZB_DEVICE_ADDED
#define S_ZB_DEVICE_ADDED "Device added to SUPLA."
#endif
#ifndef S_ZB_FAILED
#define S_ZB_FAILED "Failed"
#endif
#ifndef S_ZB_FINGERPRINT
#define S_ZB_FINGERPRINT "Fingerprint:"
#endif
#ifndef S_ZB_FINISH_LEARN
#define S_ZB_FINISH_LEARN "Finish or stop learning before saving."
#endif
#ifndef S_ZB_GENERAL_MEASUREMENT
#define S_ZB_GENERAL_MEASUREMENT "General-purpose measurement (KPOP)"
#endif
#ifndef S_ZB_GUI_PROFILE
#define S_ZB_GUI_PROFILE "profile configured in GUI"
#endif
#ifndef S_ZB_HA_UNAVAILABLE
#define S_ZB_HA_UNAVAILABLE "HA endpoint unavailable. Retry interview first."
#endif
#ifndef S_ZB_INACTIVE
#define S_ZB_INACTIVE "Inactive"
#endif
#ifndef S_ZB_INPUT_CLUSTERS
#define S_ZB_INPUT_CLUSTERS "Input clusters:"
#endif
#ifndef S_ZB_INTERVIEWING
#define S_ZB_INTERVIEWING "Interviewing"
#endif
#ifndef S_ZB_INTERVIEW_AFTER
#define S_ZB_INTERVIEW_AFTER "Retry interview is available after the device rejoins and its NWK address is known."
#endif
#ifndef S_ZB_INTERVIEW_MISSING
#define S_ZB_INTERVIEW_MISSING "Some interview responses could not be obtained."
#endif
#ifndef S_ZB_JOINED
#define S_ZB_JOINED "Joined"
#endif
#ifndef S_ZB_KPOP_FAILED
#define S_ZB_KPOP_FAILED "Could not save KPOP unit"
#endif
#ifndef S_ZB_KPOP_SAVED
#define S_ZB_KPOP_SAVED "KPOP unit saved. Restart Zigbee gateway to apply it."
#endif
#ifndef S_ZB_LAST_TUYA
#define S_ZB_LAST_TUYA "Last Tuya frame (EF00)"
#endif
#ifndef S_ZB_LEARNED
#define S_ZB_LEARNED "Learned"
#endif
#ifndef S_ZB_LEARN_DUPLICATE
#define S_ZB_LEARN_DUPLICATE "Cannot learn %s. This Zigbee command is already assigned to: Button %u -> %s"
#endif
#ifndef S_ZB_LEARN_MISMATCH
#define S_ZB_LEARN_MISMATCH "Command does not match the selected button/action. Try again."
#endif
#ifndef S_ZB_LEARN_TIMEOUT
#define S_ZB_LEARN_TIMEOUT "Learning timed out. Learned actions have been kept."
#endif
#ifndef S_ZB_LEFT
#define S_ZB_LEFT "Left"
#endif
#ifndef S_ZB_LIGHT_CONTROL
#define S_ZB_LIGHT_CONTROL "RGB + CCT control in SUPLA"
#endif
#ifndef S_ZB_LOCAL_FAILED
#define S_ZB_LOCAL_FAILED "Could not save Zigbee local control"
#endif
#ifndef S_ZB_LOCAL_NONE
#define S_ZB_LOCAL_NONE "No local action"
#endif
#ifndef S_ZB_LOCAL_SAVED
#define S_ZB_LOCAL_SAVED "Zigbee local control saved. Restart required."
#endif
#ifndef S_ZB_LOCAL_TARGET
#define S_ZB_LOCAL_TARGET "Local target:"
#endif
#ifndef S_ZB_MAIN_CHANNEL
#define S_ZB_MAIN_CHANNEL "Main channel: %s"
#endif
#ifndef S_ZB_MANUFACTURER
#define S_ZB_MANUFACTURER "Manufacturer:"
#endif
#ifndef S_ZB_MAPPED_WAIT
#define S_ZB_MAPPED_WAIT "mapped; awaiting valid value"
#endif
#ifndef S_ZB_MATCH_MAKER
#define S_ZB_MATCH_MAKER "Matched by manufacturer and model."
#endif
#ifndef S_ZB_MATCH_MAKER_EF00
#define S_ZB_MATCH_MAKER_EF00 "Matched by manufacturer, model and EF00 cluster."
#endif
#ifndef S_ZB_METER
#define S_ZB_METER "Electricity meter"
#endif
#ifndef S_ZB_METER_ALREADY
#define S_ZB_METER_ALREADY "Additional channel: electricity meter already added."
#endif
#ifndef S_ZB_METER_QUEUED
#define S_ZB_METER_QUEUED "Metering reads queued. Refresh diagnostics after the replies arrive."
#endif
#ifndef S_ZB_METER_READ
#define S_ZB_METER_READ "Read metering diagnostics"
#endif
#ifndef S_ZB_METER_UNAVAILABLE
#define S_ZB_METER_UNAVAILABLE "Metering endpoint unavailable. Retry interview first."
#endif
#ifndef S_ZB_MULTIPLE_COMMANDS
#define S_ZB_MULTIPLE_COMMANDS "Several different commands received. Choose the one to assign."
#endif
#ifndef S_ZB_NET_LAST_CMD
#define S_ZB_NET_LAST_CMD "Network diagnostic: last command from any device"
#endif
#ifndef S_ZB_NONE
#define S_ZB_NONE "None"
#endif
#ifndef S_ZB_NOT_ADDED
#define S_ZB_NOT_ADDED "Not added"
#endif
#ifndef S_ZB_NOT_LEARNED
#define S_ZB_NOT_LEARNED "Not learned"
#endif
#ifndef S_ZB_NO_CHANNELS
#define S_ZB_NO_CHANNELS "No Zigbee devices added to SUPLA."
#endif
#ifndef S_ZB_NO_NEW_DEVICE
#define S_ZB_NO_NEW_DEVICE "No newly discovered device awaiting configuration. Devices already added are listed under SUPLA channels."
#endif
#ifndef S_ZB_NO_RESTART
#define S_ZB_NO_RESTART "No Zigbee restart is pending"
#endif
#ifndef S_ZB_NO_UNIT
#define S_ZB_NO_UNIT "No unit"
#endif
#ifndef S_ZB_OUTPUT_CLUSTERS
#define S_ZB_OUTPUT_CLUSTERS "Output clusters:"
#endif
#ifndef S_ZB_PARTIAL
#define S_ZB_PARTIAL "Partial"
#endif
#ifndef S_ZB_PARTIAL_INFO
#define S_ZB_PARTIAL_INFO "Partial may reflect the local descriptor limit; it does not mean pairing failed. Events from additional endpoints remain available."
#endif
#ifndef S_ZB_PAYLOAD
#define S_ZB_PAYLOAD "Payload"
#endif
#ifndef S_ZB_PENDING_SAVE
#define S_ZB_PENDING_SAVE "Channel pending Save"
#endif
#ifndef S_ZB_PERFORM_GESTURE
#define S_ZB_PERFORM_GESTURE "Perform the gesture. The received command will appear automatically."
#endif
#ifndef S_ZB_PERFORM_PRESS
#define S_ZB_PERFORM_PRESS "Perform %s on Button %u, then refresh this page."
#endif
#ifndef S_ZB_POSSIBLE_HUMI
#define S_ZB_POSSIBLE_HUMI "Possible humidity"
#endif
#ifndef S_ZB_POSSIBLE_HUMI_BAT
#define S_ZB_POSSIBLE_HUMI_BAT "Possible humidity / battery"
#endif
#ifndef S_ZB_POSSIBLE_TEMP
#define S_ZB_POSSIBLE_TEMP "Possible temperature"
#endif
#ifndef S_ZB_PREVIEW
#define S_ZB_PREVIEW "Preview:"
#endif
#ifndef S_ZB_READY
#define S_ZB_READY "Ready"
#endif
#ifndef S_ZB_RECOGNIZED
#define S_ZB_RECOGNIZED "Recognized Zigbee device"
#endif
#ifndef S_ZB_REJOINED
#define S_ZB_REJOINED "Rejoined"
#endif
#ifndef S_ZB_REMOVED_REUSE
#define S_ZB_REMOVED_REUSE "Removed channels remain available for reuse."
#endif
#ifndef S_ZB_RESTARTING
#define S_ZB_RESTARTING "Zigbee gateway restarting."
#endif
#ifndef S_ZB_REVIEW_CONFIG
#define S_ZB_REVIEW_CONFIG "Review the configuration, then Save. Cancel discards unsaved changes."
#endif
#ifndef S_ZB_SAVED
#define S_ZB_SAVED "Saved"
#endif
#ifndef S_ZB_SAVED_BEFORE
#define S_ZB_SAVED_BEFORE "Saved before restart"
#endif
#ifndef S_ZB_SAVE_KPOP
#define S_ZB_SAVE_KPOP "Save KPOP unit"
#endif
#ifndef S_ZB_SELECTED_ACTION
#define S_ZB_SELECTED_ACTION "Selected action:"
#endif
#ifndef S_ZB_SELECT_SOURCE
#define S_ZB_SELECT_SOURCE "Select a source"
#endif
#ifndef S_ZB_SELECT_SOURCE_2
#define S_ZB_SELECT_SOURCE_2 "Select source"
#endif
#ifndef S_ZB_SELECT_TARGET
#define S_ZB_SELECT_TARGET "Select target"
#endif
#ifndef S_ZB_STAGED
#define S_ZB_STAGED "Confirmed (Staged)"
#endif
#ifndef S_ZB_STATE_LABEL
#define S_ZB_STATE_LABEL "State:"
#endif
#ifndef S_ZB_STD_OBSERVED
#define S_ZB_STD_OBSERVED "Standard source observed"
#endif
#ifndef S_ZB_STD_RECEIVED
#define S_ZB_STD_RECEIVED "Standard Zigbee value received."
#endif
#ifndef S_ZB_TEMP_HUMI
#define S_ZB_TEMP_HUMI "Temperature + humidity"
#endif
#ifndef S_ZB_TOGGLE
#define S_ZB_TOGGLE "Toggle"
#endif
#ifndef S_ZB_TRIGGER
#define S_ZB_TRIGGER "Button (ActionTrigger)"
#endif
#ifndef S_ZB_TRIGGER_ADDED
#define S_ZB_TRIGGER_ADDED "ActionTrigger added"
#endif
#ifndef S_ZB_TRIGGER_ADDED_SAVED
#define S_ZB_TRIGGER_ADDED_SAVED "ActionTrigger added &mdash; Saved"
#endif
#ifndef S_ZB_TRIGGER_CANDIDATE
#define S_ZB_TRIGGER_CANDIDATE "Button / ActionTrigger candidate"
#endif
#ifndef S_ZB_TRIGGER_CHANNEL
#define S_ZB_TRIGGER_CHANNEL "ActionTrigger channel"
#endif
#ifndef S_ZB_TURN_OFF
#define S_ZB_TURN_OFF "Turn off"
#endif
#ifndef S_ZB_TURN_ON
#define S_ZB_TURN_ON "Turn on"
#endif
#ifndef S_ZB_UNASSIGNED
#define S_ZB_UNASSIGNED "Not assigned"
#endif
#ifndef S_ZB_UNASSIGNED_SHORT
#define S_ZB_UNASSIGNED_SHORT "Unassigned"
#endif
#ifndef S_ZB_UNKNOWN
#define S_ZB_UNKNOWN "Unknown"
#endif
#ifndef S_ZB_UNKNOWN_DEVICE
#define S_ZB_UNKNOWN_DEVICE "Unknown Zigbee device"
#endif
#ifndef S_ZB_UNKNOWN_EVENT
#define S_ZB_UNKNOWN_EVENT "Unknown event"
#endif
#ifndef S_ZB_UNSAVED
#define S_ZB_UNSAVED "Unsaved changes"
#endif
#ifndef S_ZB_VALID_SOURCE
#define S_ZB_VALID_SOURCE "Select a valid Zigbee source for each main channel"
#endif
#ifndef S_ZB_VALID_VALUE
#define S_ZB_VALID_VALUE "verified by valid value"
#endif
#ifndef S_ZB_WAITING
#define S_ZB_WAITING "Waiting"
#endif
#ifndef S_ZB_WAIT_CONFIRM
#define S_ZB_WAIT_CONFIRM "Awaiting your confirmation."
#endif
#ifndef S_ZB_WAIT_ID
#define S_ZB_WAIT_ID "Waiting for manufacturer and model. Retry interview and refresh."
#endif
#ifndef S_ZB_WAIT_ID_WAKE
#define S_ZB_WAIT_ID_WAKE "Waiting for manufacturer and model. Wake the sensor, retry interview and refresh this page."
#endif
#ifndef S_ZB_WAIT_INTERVIEW
#define S_ZB_WAIT_INTERVIEW "Waiting for interview"
#endif
#ifndef S_ZB_WAIT_PRESS
#define S_ZB_WAIT_PRESS "Waiting for %s press..."
#endif
#ifndef S_ZB_WAIT_RESPONSE
#define S_ZB_WAIT_RESPONSE "waiting for response"
#endif
#ifndef S_ZB_WAIT_VALUES
#define S_ZB_WAIT_VALUES "Waiting for Zigbee values. Wake the sensor and refresh this page."
#endif
#ifndef S_ZB_WAIT_ZCL
#define S_ZB_WAIT_ZCL "cluster declared; awaiting ZCL value"
#endif
#ifndef S_ZB_ZCL_DETAILS
#define S_ZB_ZCL_DETAILS "Zigbee source details"
#endif
#ifndef S_ZB_ZCL_INCOMPLETE
#define S_ZB_ZCL_INCOMPLETE "Incomplete ZCL frame"
#endif
#ifndef S_ZB_ADDITIONAL_MEASUREMENT
#define S_ZB_ADDITIONAL_MEASUREMENT "Additional measurement:"
#endif
#ifndef S_ZB_BATTERY_ALTERNATIVE
#define S_ZB_BATTERY_ALTERNATIVE "Battery remains an alternative."
#endif
#ifndef S_ZB_BATTERY_REPORTED
#define S_ZB_BATTERY_REPORTED "Battery, if reported:"
#endif
#ifndef S_ZB_BIN_SOURCE_DP
#define S_ZB_BIN_SOURCE_DP "VirtualBinary source: DP %u (0 = active, 1 = inactive)"
#endif
#ifndef S_ZB_BIN_SOURCE_IAS
#define S_ZB_BIN_SOURCE_IAS "VirtualBinary source: IAS Zone status (alarm = active)"
#endif
#ifndef S_ZB_BIN_SOURCE_OCC
#define S_ZB_BIN_SOURCE_OCC "VirtualBinary source: standard ZCL Occupancy Sensing"
#endif
#ifndef S_ZB_BUILTIN_GESTURES
#define S_ZB_BUILTIN_GESTURES "Actions: cluster 0x0006, Tuya command 0xFD; 0 = single, 1 = double, 2 = hold."
#endif
#ifndef S_ZB_CHANNEL_FUNCTION
#define S_ZB_CHANNEL_FUNCTION "SUPLA channel function"
#endif
#ifndef S_ZB_CHOOSE_REVIEW
#define S_ZB_CHOOSE_REVIEW "Choose a function, review sources in Configure, then Save."
#endif
#ifndef S_ZB_COMMAND_MISSING
#define S_ZB_COMMAND_MISSING "unavailable (incomplete header)"
#endif
#ifndef S_ZB_COMMAND_RECEIVED
#define S_ZB_COMMAND_RECEIVED "Command received"
#endif
#ifndef S_ZB_CONFIRM_SOURCE
#define S_ZB_CONFIRM_SOURCE "Requires confirmation:</strong> choose a source and verify its meaning before Save."
#endif
#ifndef S_ZB_DECLARED_CLUSTER
#define S_ZB_DECLARED_CLUSTER "Endpoint %u; declared cluster: 0x%04X; source: %s"
#endif
#ifndef S_ZB_DISPLAYED_BUTTONS
#define S_ZB_DISPLAYED_BUTTONS "Displayed buttons"
#endif
#ifndef S_ZB_DP_HINT
#define S_ZB_DP_HINT "Suggested meanings are unverified. Low DP numbers are a priority hint, not proof of a measurement. Ambiguous sources require selection in Configure. Only Save confirms the mapping."
#endif
#ifndef S_ZB_EP_BATTERY
#define S_ZB_EP_BATTERY "Endpoint %u battery: %s"
#endif
#ifndef S_ZB_EP_DESCRIPTOR
#define S_ZB_EP_DESCRIPTOR " (descriptor unavailable)"
#endif
#ifndef S_ZB_EP_HUMI
#define S_ZB_EP_HUMI "Endpoint %u humidity: %s"
#endif
#ifndef S_ZB_EP_TEMP
#define S_ZB_EP_TEMP "Endpoint %u temperature: %s"
#endif
#ifndef S_ZB_FORM_UNSAVED
#define S_ZB_FORM_UNSAVED "Current form selections (unsaved)"
#endif
#ifndef S_ZB_HUMI_PREVIEW
#define S_ZB_HUMI_PREVIEW "verify the source and preview."
#endif
#ifndef S_ZB_HUMI_SUGGEST
#define S_ZB_HUMI_SUGGEST "Humidity: Suggested"
#endif
#ifndef S_ZB_IAS_CONFIRM
#define S_ZB_IAS_CONFIRM "require confirmation in Configure."
#endif
#ifndef S_ZB_IAS_RECEIVED
#define S_ZB_IAS_RECEIVED "IAS Zone status received. Sensor type and open/closed polarity "
#endif
#ifndef S_ZB_LIGHT_RANGE
#define S_ZB_LIGHT_RANGE "White temperature uses the device range when reported; fallback: approximately 2700&ndash;6500 K."
#endif
#ifndef S_ZB_LIGHT_SAME_CHANNEL
#define S_ZB_LIGHT_SAME_CHANNEL "RGB color, brightness and white temperature use the same SUPLA channel as local RGB + CCT lighting."
#endif
#ifndef S_ZB_LIGHT_STANDARD
#define S_ZB_LIGHT_STANDARD "Standard Zigbee On/Off, Level and Color Control."
#endif
#ifndef S_ZB_LOCALE_EVERY_3
#define S_ZB_LOCALE_EVERY_3 " (every 3 s)"
#endif
#ifndef S_ZB_LOCAL_ACTION
#define S_ZB_LOCAL_ACTION "Action:"
#endif
#ifndef S_ZB_LOCAL_BINARY_OFF
#define S_ZB_LOCAL_BINARY_OFF "Binary inactive"
#endif
#ifndef S_ZB_LOCAL_BINARY_ON
#define S_ZB_LOCAL_BINARY_ON "Binary active"
#endif
#ifndef S_ZB_LOCAL_RELAY
#define S_ZB_LOCAL_RELAY "Relay / GPIO %d [%u]"
#endif
#ifndef S_ZB_MAP_BAT_BIN
#define S_ZB_MAP_BAT_BIN "Battery source: %u; binary source: %u; binary function: %u"
#endif
#ifndef S_ZB_MAP_EXTRA
#define S_ZB_MAP_EXTRA "Additional measurement source: %u; divisor: %u; cluster: 0x%04X; attribute: 0x%04X; unit: %u"
#endif
#ifndef S_ZB_MAP_ORIGIN
#define S_ZB_MAP_ORIGIN "Mapping origin: %u; measurement type: %u; required signature: 0x%02X"
#endif
#ifndef S_ZB_MAP_TEMP_HUMI
#define S_ZB_MAP_TEMP_HUMI "Temperature source: %u; divisor: %u<br>Humidity source: %u; divisor: %u"
#endif
#ifndef S_ZB_MEASUREMENT
#define S_ZB_MEASUREMENT "Measurement:"
#endif
#ifndef S_ZB_METER_SCALES
#define S_ZB_METER_SCALES "Device scaling when available; fallback V, mA, W, 0.01 kWh is unverified."
#endif
#ifndef S_ZB_METER_VALUES
#define S_ZB_METER_VALUES "Voltage, current, power and energy. Unverified fallback scales: V, mA, W, 0.01 kWh."
#endif
#ifndef S_ZB_NETWORK_CHANNEL
#define S_ZB_NETWORK_CHANNEL "SUPLA channel %u"
#endif
#ifndef S_ZB_NO_EF00
#define S_ZB_NO_EF00 "No EF00 frame captured for this device yet. This does not prove absence of transmission: capture requires the current discovered IEEE and a resolved source address."
#endif
#ifndef S_ZB_PRESENT_SOURCE
#define S_ZB_PRESENT_SOURCE "%s source: %s; transport: %s; status: %s"
#endif
#ifndef S_ZB_PROFILE_ONLY_SAVE
#define S_ZB_PROFILE_ONLY_SAVE "Only Save stores the mapping."
#endif
#ifndef S_ZB_RAW_EXPLAIN
#define S_ZB_RAW_EXPLAIN "Raw values are unscaled; signed values retain their raw bits. HEX includes string length prefixes; at most 32 bytes per attribute. "
#endif
#ifndef S_ZB_RAW_LENGTH
#define S_ZB_RAW_LENGTH "Raw length: %u bytes; HEX: "
#endif
#ifndef S_ZB_RAW_STATUS
#define S_ZB_RAW_STATUS "Status FF: no valid response captured; FE: SDK send failed; FD: cluster not declared, read skipped; other nonzero: ZCL error."
#endif
#ifndef S_ZB_RAW_TRUNCATED
#define S_ZB_RAW_TRUNCATED "Payload HEX truncated: capture buffer is limited to 256 bytes including ZCL header."
#endif
#ifndef S_ZB_RAW_TUYA_MATCH
#define S_ZB_RAW_TUYA_MATCH "Tuya DP %u / type 0x%02X / raw %ld &mdash; meaning requires confirmation"
#endif
#ifndef S_ZB_REJOIN_CHANNEL
#define S_ZB_REJOIN_CHANNEL "Pairing again does not create another channel."
#endif
#ifndef S_ZB_SAVED_CHANNELS
#define S_ZB_SAVED_CHANNELS "Saved Zigbee channels"
#endif
#ifndef S_ZB_ADD_TAMPER_CHANNEL
#define S_ZB_ADD_TAMPER_CHANNEL "Add tamper channel"
#endif
#ifndef S_ZB_TAMPER
#define S_ZB_TAMPER "Tamper"
#endif
#ifndef S_ZB_SAVE_FUNCTION
#define S_ZB_SAVE_FUNCTION "Save channel function"
#endif
#ifndef S_ZB_SOURCE_HEADING
#define S_ZB_SOURCE_HEADING "Source:</strong>"
#endif
#ifndef S_ZB_SUGGESTED_BINARY
#define S_ZB_SUGGESTED_BINARY "Suggested: VirtualBinary / binary sensor"
#endif
#ifndef S_ZB_SUGGESTED_CHECK
#define S_ZB_SUGGESTED_CHECK "values require confirmation "
#endif
#ifndef S_ZB_SUGGESTED_READINGS
#define S_ZB_SUGGESTED_READINGS "against the device readings in Configure."
#endif
#ifndef S_ZB_TEMP_PREVIEW
#define S_ZB_TEMP_PREVIEW "check the preview."
#endif
#ifndef S_ZB_TEMP_SUGGEST
#define S_ZB_TEMP_SUGGEST "Temperature: Suggested"
#endif
#ifndef S_ZB_TUYA_FRAME_FILTER
#define S_ZB_TUYA_FRAME_FILTER "Excluded from this device's Received values by source endpoint filter: selected endpoint is %u."
#endif
#ifndef S_ZB_TUYA_FRAME_HEADER
#define S_ZB_TUYA_FRAME_HEADER "Source endpoint: %u; destination endpoint: %u<br>EF00 ZCL frame length: %u bytes; decoded DPs: %u<br>%s"
#endif
#ifndef S_ZB_WAITING_COLON
#define S_ZB_WAITING_COLON "Waiting:"
#endif
#ifndef S_ZB_ZCL_COMMAND
#define S_ZB_ZCL_COMMAND "ZCL command:"
#endif
#ifndef S_ZB_ADD_LABEL
#define S_ZB_ADD_LABEL ">Add %s"
#endif
#ifndef S_ZB_BTN_LEARNED_MASK
#define S_ZB_BTN_LEARNED_MASK "Button %u</strong> &nbsp; Single %s &nbsp; Double %s &nbsp; Hold %s"
#endif
#ifndef S_ZB_CHANNEL_BARE
#define S_ZB_CHANNEL_BARE ">Channel <select"
#endif
#ifndef S_ZB_CHANNEL_LABEL
#define S_ZB_CHANNEL_LABEL "Channel:"
#endif
#ifndef S_ZB_DATA_LENGTH
#define S_ZB_DATA_LENGTH "Payload (%u B%s): %s"
#endif
#ifndef S_ZB_DIVIDER_LABEL
#define S_ZB_DIVIDER_LABEL "'>Divisor"
#endif
#ifndef S_ZB_FN_ALARM
#define S_ZB_FN_ALARM "Alarm armament"
#endif
#ifndef S_ZB_FN_DOOR
#define S_ZB_FN_DOOR "Door opening"
#endif
#ifndef S_ZB_FN_FLOOD
#define S_ZB_FN_FLOOD "Flood"
#endif
#ifndef S_ZB_FN_GARAGE
#define S_ZB_FN_GARAGE "Garage door opening"
#endif
#ifndef S_ZB_FN_GATE
#define S_ZB_FN_GATE "Gate opening"
#endif
#ifndef S_ZB_FN_GATEWAY
#define S_ZB_FN_GATEWAY "Gateway opening"
#endif
#ifndef S_ZB_FN_HOTEL
#define S_ZB_FN_HOTEL "Hotel card"
#endif
#ifndef S_ZB_FN_LEVEL
#define S_ZB_FN_LEVEL "Container level"
#endif
#ifndef S_ZB_FN_MAIL
#define S_ZB_FN_MAIL "Mail"
#endif
#ifndef S_ZB_FN_MOTION
#define S_ZB_FN_MOTION "Motion sensor"
#endif
#ifndef S_ZB_FN_NO_LIQUID
#define S_ZB_FN_NO_LIQUID "No liquid"
#endif
#ifndef S_ZB_FN_ROOF_WINDOW
#define S_ZB_FN_ROOF_WINDOW "Roof window opening"
#endif
#ifndef S_ZB_FN_SHUTTER
#define S_ZB_FN_SHUTTER "Roller shutter opening"
#endif
#ifndef S_ZB_FN_WINDOW
#define S_ZB_FN_WINDOW "Window opening"
#endif
#ifndef S_ZB_HINT_IAS
#define S_ZB_HINT_IAS "IAS Zone command (not proof of a button)"
#endif
#ifndef S_ZB_HINT_MOVE
#define S_ZB_HINT_MOVE "Move (possible hold)"
#endif
#ifndef S_ZB_HINT_MULTISTATE
#define S_ZB_HINT_MULTISTATE "Multistate Input command"
#endif
#ifndef S_ZB_HINT_MULTISTATE_ATTR
#define S_ZB_HINT_MULTISTATE_ATTR "Multistate Input PresentValue (not a wire command)"
#endif
#ifndef S_ZB_HINT_SCENE
#define S_ZB_HINT_SCENE "Scenes command"
#endif
#ifndef S_ZB_HINT_STEP
#define S_ZB_HINT_STEP "Step"
#endif
#ifndef S_ZB_HINT_STOP
#define S_ZB_HINT_STOP "Stop (possible release)"
#endif
#ifndef S_ZB_HINT_TUYA
#define S_ZB_HINT_TUYA "Decoded Tuya DP (not a wire command)"
#endif
#ifndef S_ZB_HUM_LABEL
#define S_ZB_HUM_LABEL "Humidity:"
#endif
#ifndef S_ZB_LOW_DP
#define S_ZB_LOW_DP "Low DP"
#endif
#ifndef S_ZB_OCCUPANCY
#define S_ZB_OCCUPANCY "Occupancy Sensing"
#endif
#ifndef S_ZB_RAW_EP
#define S_ZB_RAW_EP "Endpoint %u, DP %u, datatype 0x%02X, raw %ld"
#endif
#ifndef S_ZB_RAW_LABEL
#define S_ZB_RAW_LABEL " (raw %ld)"
#endif
#ifndef S_ZB_REQUIRES_CONFIRM
#define S_ZB_REQUIRES_CONFIRM " (requires confirmation)"
#endif
#ifndef S_ZB_ROLE_DIMMER
#define S_ZB_ROLE_DIMMER "Dimmer"
#endif
#ifndef S_ZB_ROLE_ELECTRIC
#define S_ZB_ROLE_ELECTRIC "Electrical measurement (attributes and scaling unknown)"
#endif
#ifndef S_ZB_ROLE_IAS
#define S_ZB_ROLE_IAS "Security sensor (zone type unknown)"
#endif
#ifndef S_ZB_ROLE_METER
#define S_ZB_ROLE_METER "Metering (units and scaling unknown)"
#endif
#ifndef S_ZB_ROLE_OCCUPANCY
#define S_ZB_ROLE_OCCUPANCY "Occupancy / motion"
#endif
#ifndef S_ZB_ROLE_PRESSURE
#define S_ZB_ROLE_PRESSURE "Pressure"
#endif
#ifndef S_ZB_ROLE_SWITCH
#define S_ZB_ROLE_SWITCH "Switch"
#endif
#ifndef S_ZB_SOURCES_LABEL
#define S_ZB_SOURCES_LABEL "'>Source"
#endif
#ifndef S_ZB_SUGGESTED
#define S_ZB_SUGGESTED "Suggested"
#endif
#ifndef S_ZB_TEMP_LABEL
#define S_ZB_TEMP_LABEL "Temperature:"
#endif
#ifndef S_ZB_TUYA_BAD_APS
#define S_ZB_TUYA_BAD_APS "Rejected by APS status/profile filter"
#endif
#ifndef S_ZB_TUYA_BAD_CMD
#define S_ZB_TUYA_BAD_CMD "Unsupported command: DP parser accepts only 0x01 and 0x02"
#endif
#ifndef S_ZB_TUYA_BAD_DP
#define S_ZB_TUYA_BAD_DP "Malformed format: incomplete DP header"
#endif
#ifndef S_ZB_TUYA_BAD_EP
#define S_ZB_TUYA_BAD_EP "Rejected by endpoint filter: destination must be 1, source must be nonzero"
#endif
#ifndef S_ZB_TUYA_BAD_LENGTH
#define S_ZB_TUYA_BAD_LENGTH "Malformed format: invalid DP length"
#endif
#ifndef S_ZB_TUYA_BAD_REPORT
#define S_ZB_TUYA_BAD_REPORT "Malformed format: incomplete Tuya report"
#endif
#ifndef S_ZB_TUYA_BAD_TYPES
#define S_ZB_TUYA_BAD_TYPES "No supported DP types/lengths in this report"
#endif
#ifndef S_ZB_TUYA_BAD_ZCL
#define S_ZB_TUYA_BAD_ZCL "Malformed format: incomplete or invalid ZCL header"
#endif
#ifndef S_ZB_TUYA_OK
#define S_ZB_TUYA_OK "Supported DPs decoded successfully"
#endif
#ifndef S_ZB_TUYA_STATUS
#define S_ZB_TUYA_STATUS "Gateway status request (not a DP report)"
#endif
#ifndef S_ZB_ZCL_HUM
#define S_ZB_ZCL_HUM "Relative Humidity"
#endif
#ifndef S_ZB_ZCL_IAS
#define S_ZB_ZCL_IAS "IAS Zone status"
#endif
#ifndef S_ZB_ZCL_LIGHT
#define S_ZB_ZCL_LIGHT "Illuminance Measurement"
#endif
#ifndef S_ZB_ZCL_TEMP
#define S_ZB_ZCL_TEMP "Temperature Measurement"
#endif
#ifndef S_ZB_PORTABLE_PREVIEW
#define S_ZB_PORTABLE_PREVIEW "Show available profiles"
#endif
#ifndef S_ZB_PORTABLE_AVAILABLE
#define S_ZB_PORTABLE_AVAILABLE "Available profiles"
#endif
#ifndef S_ZB_PORTABLE_DEVICE
#define S_ZB_PORTABLE_DEVICE "Device"
#endif
#ifndef S_ZB_PORTABLE_MAPPING
#define S_ZB_PORTABLE_MAPPING "Mapping"
#endif
#ifndef S_ZB_PORTABLE_METER_ON
#define S_ZB_PORTABLE_METER_ON "With electricity meter"
#endif
#ifndef S_ZB_PORTABLE_METER_OFF
#define S_ZB_PORTABLE_METER_OFF "Without electricity meter"
#endif
#ifndef S_ZB_PORTABLE_METER_CONFLICT
#define S_ZB_PORTABLE_METER_CONFLICT "Meter setting requires selection"
#endif

#ifndef S_LUA_TITLE
#define S_LUA_TITLE "Lua scripts"
#define S_LUA_SOURCE "Lua source"
#define S_LUA_SCRIPT "Script"
#define S_LUA_CHANNEL_TAB "Channels"
#define S_LUA_PLACEHOLDER "Paste Lua code here. Open Channels to copy channel data and examples for ChatGPT."
#define S_LUA_SIM_HELP "Test the code from Script with sample data. Simulation does not control devices or send notifications."
#define S_LUA_DATA_HELP "Enter alias, field, phase and value, one reading per line. Use 0 for fields without a phase and nil for missing data."
#define S_LUA_DELAY "Second reading after (ms, 0 disables)"
#define S_LUA_CONFIRM_DELETE "Delete the saved script and any previous version?"
#define S_LUA_LOG_EX "Show a message in the result"
#define S_LUA_PUSH_EX "Send a push notification on start"
#define S_LUA_TIMER_EX "Show a message after 5 seconds"
#define S_LUA_TIMER_MSG "5 seconds have passed"
#define S_LUA_TEMP_EX "Temperature at startup and on change"
#define S_LUA_HUM_EX "Notify above 70% humidity"
#define S_LUA_HUM_MSG "Humidity exceeded 70%"
#define S_LUA_STATE_EX "Read the relay state"
#define S_LUA_AUTOSTART "Start automatically after the device restarts"
#define S_LUA_RESTART_HINT "Automatic startup is off. Select Save and run to start the script."
#define S_LUA_READ_ERROR "Unable to read the saved Lua script."
#define S_LUA_TEST_MSG "Script running"
#define S_LUA_RESULT "The result appears above. The sample value replaces the sensor reading only during simulation."
#define S_LUA_SIMULATION "Simulation"
#define S_LUA_CHECK "Check"
#define S_LUA_REFRESH "Refresh result"
#define S_LUA_CHECK_OK "Code checked. Select Save and run to start it."
#define S_LUA_SIMULATE "Simulate"
#define S_LUA_RUN "Save and run"
#define S_LUA_STOP "Stop"
#define S_LUA_DELETE "Delete saved script"
#define S_LUA_CHANNELS "Channels and their fields"
#define S_LUA_COPY "Copy reference"
#define S_LUA_COPY_ALL "Copy channels and examples for ChatGPT"
#define S_LUA_COPIED "Copied"
#define S_LUA_MANUAL_COPY "Copy the selected text manually."
#define S_LUA_EXPORT "SUPLA Generic NX Lua — select only the channels you need. Keep their nx.bind calls. Limit of 16 aliases, 16 subscriptions and 2 timers. Missing data is nil."
#define S_LUA_EXPORT_RULES "Use only listed fields. Control only outputs bound with true. One nx.on_start per script. One push attempt per minute. nx.protect is simulation only."
#define S_LUA_EXPORT_EXAMPLES "Independent examples. Replace sample aliases with matching aliases from the list above. Ask the user if a channel is missing."
#define S_LUA_EXPORT_TEST "Provide separate simulation data as alias field phase value. Use 0 for non-phase fields and 1–3 for meters. Test nil too."
#define S_LUA_RELAY "Relay", "relay"
#define S_LUA_BINARY "Binary sensor", "binary"
#define S_LUA_THERMOMETER "Temperature sensor", "temperature"
#define S_LUA_HYGROMETER "Humidity sensor", "humidity"
#define S_LUA_TEMP_HUM "Temperature and humidity sensor", "climate"
#define S_LUA_METER "Electricity meter", "meter"
#define S_LUA_SEARCH "Search by number, name, source or field"
#define S_LUA_EXPANDER "Expander"
#define S_LUA_CONTROL "Read and control"
#define S_LUA_READ_ONLY "Read only"
#define S_LUA_OPEN "Sensor state"
#define S_LUA_INSERT "Insert into editor"
#define S_LUA_BUSY "Script processing. Select Refresh result."
#define S_LUA_RUNNING "Script running"
#define S_LUA_STOPPED "Script stopped"
#define S_LUA_INVALID_SAMPLES "Invalid simulation data"
#define S_LUA_NO_ACTIONS "No decisions or actions in simulation"
#define S_LUA_QUEUE_FULL "Queue full. Script stopped."
#define S_LUA_NO_MEMORY "Insufficient resources to start Lua"
#define S_LUA_STORAGE_ERROR "Lua storage error"
#define S_LUA_BINDING_ERROR "Invalid channel binding or missing action permission"
#define S_LUA_ACTION_DONE "state read from channel"
#define S_LUA_ACTION_REJECTED "rejected or state unconfirmed"
#define S_LUA_NOTIFICATION_PLANNED "Planned SUPLA notification"
#define S_LUA_NOTIFICATION_AGE "Last push result · %lu s ago"
#define S_LUA_NOTIFICATION_SUBMITTED "Send requested. Delivery is unconfirmed. Check device notifications in SUPLA Cloud."
#define S_LUA_NOTIFICATION_UNAVAILABLE "Notification skipped. SUPLA Cloud or notification registration is unavailable."
#define S_LUA_NOTIFICATION_LIMIT "Notification skipped. Limit is one attempt per minute."
#define S_LUA_NOTIFICATION_EXPIRED "Expired notification skipped."
#endif
