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
#define S_FN_SHUTTER_UP "Shutter motor up"
#endif
#ifndef S_FN_SHUTTER_DOWN
#define S_FN_SHUTTER_DOWN "Shutter motor down"
#endif
#ifndef S_FN_BINARY_SENSOR
#define S_FN_BINARY_SENSOR "Binary sensor"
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
#ifndef S_BUTTON_ROLLER_UP
#define S_BUTTON_ROLLER_UP "Roller shutter: Up"
#endif
#ifndef S_BUTTON_ROLLER_DOWN
#define S_BUTTON_ROLLER_DOWN "Roller shutter: Down"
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
