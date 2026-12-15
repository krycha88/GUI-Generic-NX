// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "zigbee_bridge.h"

#ifdef SUPLA_ZIGBEE

#include "../language/language.h"

#include <Arduino.h>

#if !defined(CONFIG_IDF_TARGET_ESP32C6) || !defined(ZIGBEE_MODE_ZCZR)
#error "SUPLA_ZIGBEE requires ESP32-C6 in Zigbee coordinator mode"
#endif

#include <Zigbee.h>
#include <esp_coexist.h>
#include <esp_zigbee_secur.h>
#include <aps/esp_zigbee_aps.h>
#include <SuplaDevice.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/log_wrapper.h>
#include <supla/sensor/virtual_therm_hygro_meter.h>
#include <supla/sensor/virtual_thermometer.h>
#include <supla/sensor/virtual_hygromometer.h>
#include <supla/sensor/virtual_binary.h>
#include <supla/sensor/general_purpose_measurement.h>
#include <supla/sensor/one_phase_electricity_meter.h>
#include <supla/control/action_trigger.h>
#include <supla/control/virtual_relay.h>
#include <supla/control/lighting_pwm_base.h>
#include <supla/local_action.h>
#include <supla/events.h>

#include "../device/device_config.h"
#include "../device/channel_manager.h"
#include "../device/zigbee_subdevice.h"
#include "zigbee_interview.h"
#include "zigbee_capabilities.h"
#include "zigbee_definitions.h"
#include "zigbee_tuya.h"

#include <cmath>
#include <new>
#include <memory>
#include <cJSON.h>
#include "zigbee_build_profiles.h"


bool zb_apsde_data_indication_handler(esp_zb_apsde_data_ind_t frame);
extern ChannelManager cm;

namespace {
constexpr char kZigbeeConfigKey[] = "zigbee";
constexpr size_t kMaxConfigSize = 4608;
struct ConfigBuffer {
  uint8_t *data;
  size_t size;
  size_t position = 0;

  size_t read(uint8_t *destination, size_t length) {
    if (length > size - position) return 0;
    memcpy(destination, data + position, length);
    position += length;
    return length;
  }
  size_t write(const uint8_t *source, size_t length) {
    if (length > size - position) return 0;
    memcpy(data + position, source, length);
    position += length;
    return length;
  }
  size_t write(uint8_t value) { return write(&value, 1); }
  bool available() const { return position < size; }
};
ZigbeeThermostat endpoint(1);
class BasicClientEndpoint : public ZigbeeEP {
 public:
  BasicClientEndpoint();
  void zbReadBasicCluster(const esp_zb_zcl_attribute_t *attribute) override;
};
BasicClientEndpoint basicClientEndpoint;
constexpr uint8_t kStorageVersion = 17;
constexpr uint8_t kSubDeviceStorageVersion = 15;
constexpr uint8_t kLegacyStorageVersion = 14;
constexpr uint8_t kBaseRecordSize = 12;
constexpr uint8_t kBinaryProfileTag = 2;
constexpr uint8_t kLocalBindingTag = 3;
constexpr uint8_t kButtonSignatureTag = 4;
constexpr uint8_t kKpopProfileTag = 5;
constexpr uint8_t kMaxSensors = 16;
bool assignmentsLoaded = false;
bool configWritable = false;
bool configInitiallyMissing = false;
bool configNeedsMigration = false;
constexpr uint8_t kNetworkQueueSize = 16;
constexpr uint8_t kEventQueueSize = 8;
constexpr uint16_t kDeviceAnnounceCluster = 0x0013;
enum class NetworkEventType : uint8_t { Announce, Leave };
struct NetworkEvent {
  uint8_t ieee[8];
  uint16_t nwk;
  uint8_t flags;
  NetworkEventType type;
};
enum class LocalEvent : uint8_t {
  SinglePress,
  DoublePress,
  Hold,
  BinaryActive,
  BinaryInactive,
};
struct ZigbeeEvent {
  uint8_t ieee[8];
  uint8_t endpoint;
  ZigbeeBridge::PhysicalButtonIdentity button;
  uint8_t recordIndex;
  LocalEvent event;
};
struct SensorRecord {
  uint8_t ieee[8];
  uint8_t endpoint;
  uint8_t channel;
  uint8_t profileId;
  ZigbeeBridge::MeasurementType measurementType;
  ZigbeeBridge::LocalBinding localBindings[3];
  uint8_t subDeviceId;
};
static_assert(sizeof(SensorRecord) == 19,
              "Invalid Zigbee sensor record size");
struct Profile {
  char manufacturer[33];
  char model[33];
  ZigbeeBridge::MeasurementType measurementType;
  ZigbeeBridge::Source temperature;
  ZigbeeBridge::Source humidity;
  uint8_t batteryDp;
  uint8_t binaryDp;
  uint16_t binaryFunction;
  uint8_t addTamper;
  ZigbeeBridge::Source kpop;
  uint16_t kpopCluster;
  uint16_t kpopAttribute;
  uint8_t kpopUnit;
};
constexpr uint8_t kStandardProfile = 0xFF;
constexpr uint8_t kIasZoneSource = 0xFE;
constexpr uint16_t kIasAlarmMask = 0x0003;
constexpr uint16_t kIasTamperMask = 0x0004;
constexpr uint16_t kCoolkitTamperCluster = 0xFC11;
constexpr uint16_t kCoolkitTamperAttribute = 0x2000;
constexpr uint16_t kCoolkitManufacturer = 0x1286;

static_assert((kIasAlarmMask & kIasTamperMask) == 0, "IAS alarm and tamper bits must be independent");
struct PendingReading {
  uint8_t ieee[8];
  uint8_t endpoint;
  float temperature;
  float humidity;
  bool hasTemperature;
  bool hasHumidity;
  bool binary;
  bool hasBinary;
  double kpop;
  bool hasKpop;
  uint8_t batteryLevel;
  bool hasBattery;
  bool hasIasStatus;
  bool tamper;
  bool occupied;
};
SensorRecord records[kMaxSensors] = {};
struct LatestReading {
  bool hasExternalTamper;
  float temperature;
  float humidity;
  bool hasTemperature;
  bool hasHumidity;
  bool binary;
  bool hasBinary;
  double kpop;
  bool hasKpop;
  uint8_t batteryLevel;
  bool hasBattery;
};
LatestReading latest[kMaxSensors] = {};
Supla::Sensor::VirtualThermHygroMeter *sensors[kMaxSensors] = {};
Supla::Sensor::VirtualThermometer *thermometers[kMaxSensors] = {};
Supla::Sensor::VirtualHygroMeter *hygrometers[kMaxSensors] = {};
Supla::Sensor::VirtualBinary *binarySensors[kMaxSensors] = {};
struct BinaryInitialRead {
  uint32_t sentAt;
  uint8_t attempts, sequence;
  bool apsPending;
  bool coolkitUnsupported;
};
BinaryInitialRead binaryInitialReads[kMaxSensors] = {};
constexpr uint8_t kBinaryInitialReadAttempts = 3;
constexpr uint32_t kBinaryInitialReadRetryMs = 60000;
bool binaryValueReceived[kMaxSensors] = {};
// Bits 0/1: received temperature/humidity; bits 2/3/4: sent ZCL temperature/humidity/Tuya query.
uint8_t climateStartup[kMaxSensors] = {};
Supla::Sensor::GeneralPurposeMeasurement *kpopSensors[kMaxSensors] = {};
Supla::Sensor::OnePhaseElectricityMeter *electricityMeters[kMaxSensors] = {};
struct MeterReading {
  uint64_t raw[4] = {};
  uint32_t multiplier[4] = {1, 1, 1, 1};
  uint32_t divisor[4] = {1, 1000, 1, 100};
  uint16_t received = 0;
  bool pending = false;
  bool requested = false;
  uint32_t refreshAt = 0;
  bool energyKwh = true;
  uint8_t retries = 0;
};
MeterReading meterReadings[kMaxSensors] = {};
Supla::Control::ActionTrigger *buttonTriggers[kMaxSensors] = {};
Supla::LocalAction localActions[kMaxSensors] = {};
uint8_t localActionSlots[kMaxSensors] = {};
ZigbeeEvent eventQueue[kEventQueueSize] = {};
uint8_t eventQueueHead = 0;
uint8_t eventQueueCount = 0;
uint16_t eventsDropped = 0;
PendingReading pending[kMaxSensors] = {};
Profile profiles[kMaxSensors] = {};
ZigbeeBridge::ButtonSignature buttonSignatures[kMaxSensors][3] = {};
uint8_t recordCount = 0;
uint8_t profileCount = 0;
portMUX_TYPE readingsLock = portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE networkLock = portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE eventLock = portMUX_INITIALIZER_UNLOCKED;
NetworkEvent networkQueue[kNetworkQueueSize] = {};
uint8_t networkQueueHead = 0;
uint8_t networkQueueCount = 0;
uint16_t networkEventsDropped = 0;
ZigbeeBridge::DiscoveredDevice discovered = {};
uint16_t discoveredShortAddress = 0xFFFF;
bool discoveryPresent = false;
ZigbeeBridge::LastCommand lastCommand = {};
bool lastCommandPresent = false;
ZigbeeBridge::LastCommand deviceLastCommand = {};
bool deviceLastCommandPresent = false;
bool tuyaQueryPending = false;
bool tuyaGatewayStatusPending = false;
uint16_t tuyaGatewayStatusAddress = 0xFFFF;
uint8_t tuyaGatewayStatusEndpoint = 0;
uint8_t tuyaGatewayStatusSequence = 0;
bool iasEnrollPending = false;
uint16_t iasEnrollAddress = 0xFFFF;
uint8_t iasEnrollEndpoint = 0;
uint8_t iasEnrollSequence = 0;
uint16_t iasCieWritten[8] = {};
uint8_t iasCieWrittenCount = 0;
uint32_t appliedInterviewGeneration = 0;
bool stackStarted = false;
bool stackStopped = false;
bool stackAttempted = false;
bool restartScheduled = false;
bool restartPending = false;
bool sendZclLocked(uint16_t shortAddress, uint8_t endpoint, uint16_t cluster,
                   uint8_t *frame, uint8_t length);

uint8_t meteringIeee[8] = {};
uint8_t meteringEndpoint = 0, meteringReadStep = 2;
uint8_t meteringSequences[2] = {}, meteringSent = 0;
uint16_t meteringPending = 0;
uint16_t meteringReadEligible = 0;
uint32_t meteringReadAt = 0;
struct MeterReadTransaction {
  uint8_t ieee[8], endpoint, sequence, count;
  uint16_t cluster, attributes[9], eligible;
  uint32_t generation;
};
MeterReadTransaction meterReadTransactions[8] = {};
uint32_t meterReadGeneration = 0;

bool acceptMeterRead(const uint8_t *ieee, uint8_t endpoint, uint16_t cluster,
                     uint16_t attribute, uint8_t sequence, bool report) {
  MeterReadTransaction *matched = nullptr;
  if (!report)
    for (auto &transaction : meterReadTransactions)
      if (transaction.generation && transaction.endpoint == endpoint &&
          transaction.cluster == cluster && transaction.sequence == sequence &&
          memcmp(transaction.ieee, ieee, 8) == 0)
        for (uint8_t i = 0; i < transaction.count; ++i)
          if (transaction.attributes[i] == attribute && (transaction.eligible & (1U << i)))
            matched = &transaction;
  if (!report && !matched) return false;
  for (auto &transaction : meterReadTransactions)
    if (transaction.endpoint == endpoint && transaction.cluster == cluster &&
        memcmp(transaction.ieee, ieee, 8) == 0 &&
        (report || static_cast<int32_t>(transaction.generation - matched->generation) <= 0))
      for (uint8_t i = 0; i < transaction.count; ++i)
        if (transaction.attributes[i] == attribute) transaction.eligible &= ~(1U << i);
  return true;
}
constexpr uint32_t kZclReadTimeoutMs = 15000;
constexpr uint32_t kDeviceOfflineTimeoutMs = 60000;
uint8_t meteringClusters = 0;
bool meteringSelected = false;
ZigbeeBridge::MeteringDiagnostic meteringDiagnostics[14] = {};
uint8_t meteringDiagnosticCount = 0;

class ZigbeeRelay : public Supla::Control::VirtualRelay {
 public:
  ZigbeeRelay(const uint8_t address[8], uint8_t endpoint)
      : VirtualRelay(SUPLA_BIT_FUNC_POWERSWITCH), endpoint(endpoint) {
    memcpy(ieee, address, 8);
    channel.setDefaultFunction(SUPLA_CHANNELFNC_POWERSWITCH);
  }
  void onInit() override { channel.setStateOffline(); readPending = true; }
  void onLoadState() override {}
  void onSaveState() override {}
  void transmissionComplete(uint8_t sequence, uint8_t command, uint8_t status) {
    portENTER_CRITICAL(&readingsLock);
    const bool matched = transmissionAwaited && sequence == commandSequence &&
        command == static_cast<uint8_t>(sentDesired);
    if (matched) transmissionAwaited = false;
    portEXIT_CRITICAL(&readingsLock);
    SUPLA_LOG_DEBUG("Zigbee Relay APS: CH=%u EP=%u seq=%u cmd=%u status=0x%02X matched=%u",
                    channel.getChannelNumber(), endpoint, sequence, command, status, matched);
  }
  void turnOn(_supla_int_t duration = 0) override { request(true, duration); }
  void turnOff(_supla_int_t duration = 0) override { request(false, duration); }
  int32_t handleNewValueFromServer(TSD_SuplaChannelNewValue *value) override {
    SUPLA_LOG_INFO("Zigbee Relay: t=%lu ms CH=%u EP=%u SUPLA request=%u duration=%lu ms",
                   static_cast<unsigned long>(millis()), channel.getChannelNumber(), endpoint,
                   static_cast<unsigned>(static_cast<uint8_t>(value->value[0])),
                   static_cast<unsigned long>(value->DurationMS));
    if (value->DurationMS) return -1;
    return VirtualRelay::handleNewValueFromServer(value);
  }
  void confirm(uint8_t sequence, uint8_t command, uint8_t status) {
    portENTER_CRITICAL(&readingsLock);
    const bool matched = sequence == commandSequence &&
        command == static_cast<uint8_t>(sentDesired) &&
        (transmissionAwaited || (commandAwaited &&
         static_cast<int32_t>(millis() - readAt) < static_cast<int32_t>(kZclReadTimeoutMs)));
    if (matched) {
      transmissionAwaited = false;
      if (status || commandPending) commandAwaited = false;
      reportPending = false;
      if (commandPending) {
        readPending = false;
        readAwaited = false;
      }
      if (!status && !commandPending)
        for (uint8_t i = 0; i < recordCount; ++i)
          if (electricityMeters[i] && records[i].endpoint == endpoint &&
              memcmp(records[i].ieee, ieee, 8) == 0) {
            meterReadings[i].requested = false;
            meterReadings[i].refreshAt = millis();
          }
    }
    portEXIT_CRITICAL(&readingsLock);
    SUPLA_LOG_DEBUG("Zigbee Relay: t=%lu ms CH=%u EP=%u Default Response seq=%u cmd=0x%02X status=0x%02X matched=%u",
                    static_cast<unsigned long>(millis()), channel.getChannelNumber(), endpoint,
                    sequence, command, status, matched);
  }
  void report(bool value, uint8_t command, uint8_t sequence) {
    portENTER_CRITICAL(&readingsLock);
    const bool expired = readAwaited && millis() - readAt >= kZclReadTimeoutMs;
    if (command == 0x01 && (!readEligible || sequence != readSequence)) {
      if (expired) readAwaited = false;
      portEXIT_CRITICAL(&readingsLock);
      SUPLA_LOG_DEBUG("Zigbee Relay: t=%lu ms IEEE=%02X%02X%02X%02X%02X%02X%02X%02X CH=%u EP=%u cluster=0x0006 attribute=0x0000 seq=%u ignored stale Read response expired=%u",
                      static_cast<unsigned long>(millis()), ieee[7], ieee[6], ieee[5], ieee[4],
                      ieee[3], ieee[2], ieee[1], ieee[0], channel.getChannelNumber(), endpoint, sequence, expired);
      return;
    }
    const bool deferred = command == 0x0A && value != desired &&
        (commandPending || (readAt && static_cast<int32_t>(millis() - readAt) <
                                      static_cast<int32_t>(kZclReadTimeoutMs)));
    const bool confirmed = commandAwaited && !deferred;
    if (!deferred && (command == 0x01 || command == 0x0A)) {
      if (commandAwaited) readPending = false;
      readAwaited = false;
      readEligible = false;
      commandAwaited = false;
      if (command == 0x01) readAt = 0;
    }
    if (deferred) {
      if (!commandPending && !readAwaited && !readPending) {
        readPending = true;
        readAt = millis();
      }
      portEXIT_CRITICAL(&readingsLock);
      SUPLA_LOG_DEBUG("Zigbee Relay: t=%lu ms CH=%u EP=%u seq=%u conflicting Report OnOff=%u awaiting Read verification",
                      static_cast<unsigned long>(millis()), channel.getChannelNumber(), endpoint, sequence, value);
      return;
    }
    bool scheduled = false;
    if (reported != value || confirmed)
      for (uint8_t i = 0; i < recordCount; ++i)
        if (electricityMeters[i] && records[i].endpoint == endpoint &&
            memcmp(records[i].ieee, ieee, 8) == 0) {
          meterReadings[i].requested = false;
          meterReadings[i].refreshAt = millis();
          meterReadings[i].retries = 0;
          scheduled = true;
        }
    reported = value;
    reportPending = true;
    portEXIT_CRITICAL(&readingsLock);
    if (scheduled)
      SUPLA_LOG_DEBUG("Zigbee Meter: t=%lu ms IEEE=%02X%02X%02X%02X%02X%02X%02X%02X EP=%u scheduled after OnOff=%u delay=1000 ms",
                      static_cast<unsigned long>(millis()), ieee[7], ieee[6], ieee[5], ieee[4],
                      ieee[3], ieee[2], ieee[1], ieee[0], endpoint, value);
  }
  void deactivate() { enabled = false; channel.setStateOffline(); }
  bool isSwitching() const { return commandPending || commandAwaited || transmissionAwaited; }
  void iterateAlways() override {
    if (!enabled) return;
    portENTER_CRITICAL(&readingsLock);
    const bool expired = readAwaited && millis() - readAt >= kZclReadTimeoutMs;
    const uint8_t expiredSequence = readSequence;
    if (expired) readAwaited = false;
    const bool commandExpired = commandAwaited &&
        static_cast<int32_t>(millis() - readAt) >= static_cast<int32_t>(kZclReadTimeoutMs);
    if (commandExpired) {
      commandAwaited = false;
      readPending = false;
      for (uint8_t i = 0; i < recordCount; ++i)
        if (electricityMeters[i] && records[i].endpoint == endpoint &&
            memcmp(records[i].ieee, ieee, 8) == 0) {
          meterReadings[i].requested = false;
          meterReadings[i].refreshAt = millis();
        }
    }
    const bool fresh = reportPending && !commandPending && !commandAwaited;
    const bool value = reported;
    if (fresh) reportPending = false;
    portEXIT_CRITICAL(&readingsLock);
    if (expired)
      SUPLA_LOG_DEBUG("Zigbee Relay: t=%lu ms IEEE=%02X%02X%02X%02X%02X%02X%02X%02X EP=%u cluster=0x0006 attribute=0x0000 seq=%u Read timeout",
                      static_cast<unsigned long>(millis()), ieee[7], ieee[6], ieee[5], ieee[4],
                      ieee[3], ieee[2], ieee[1], ieee[0], endpoint, expiredSequence);
    if (commandExpired) {
      SUPLA_LOG_DEBUG("Zigbee Relay: t=%lu ms CH=%u EP=%u command confirmation timeout Report available=%u",
                      static_cast<unsigned long>(millis()), channel.getChannelNumber(), endpoint, fresh);
    }
    if (fresh) {
      if (value == desired) {
        readPending = false;
      }
      state = value;
      channel.setNewValue(value);
      channel.setStateOnline();
      SUPLA_LOG_INFO("Zigbee Relay: t=%lu ms CH=%u EP=%u state applied=%u",
                     static_cast<unsigned long>(millis()), channel.getChannelNumber(), endpoint, value);
    }
    if (!ZigbeeBridge::isReady() || (!commandPending && !readPending)) return;
    portENTER_CRITICAL(&readingsLock);
    const bool transmitting = transmissionAwaited;
    portEXIT_CRITICAL(&readingsLock);
    if (transmitting) return;
    const bool sendingCommand = commandPending;
    if (!sendingCommand && (readAt || commandAwaited) && static_cast<int32_t>(millis() - readAt) < 0) return;
    uint16_t nwk = 0xFFFF;
    for (uint8_t i = 0; i < ZigbeeInterview::deviceCount(); ++i) {
      ZigbeeInterview::NetworkDevice device = {};
      if (ZigbeeInterview::getNetworkDevice(i, &device) && memcmp(device.ieee, ieee, 8) == 0 &&
          device.state != ZigbeeInterview::NetworkState::Left) nwk = device.nwk;
    }
    if (nwk == 0xFFFF || !esp_zb_lock_acquire(0)) return;
    static uint8_t sequence = 0;
    uint8_t payload[] = {static_cast<uint8_t>(sendingCommand ? 0x01 : 0x00),
                         sequence++, static_cast<uint8_t>(sendingCommand ? desired : 0), 0, 0};
    const uint32_t sendStartedAt = millis();
    if (sendingCommand) {
      portENTER_CRITICAL(&readingsLock);
      commandSequence = payload[1];
      sentDesired = payload[2] != 0;
      transmissionAwaited = true;
      portEXIT_CRITICAL(&readingsLock);
    }
    if (!sendingCommand) {
      portENTER_CRITICAL(&readingsLock);
      readSequence = payload[1];
      readAwaited = true;
      readEligible = true;
      if (!commandAwaited) readAt = sendStartedAt;
      portEXIT_CRITICAL(&readingsLock);
    }
    const bool sent = sendZclLocked(nwk, endpoint, 0x0006, payload,
                                     sendingCommand ? 3 : 5);
    if (!sent && sendingCommand) {
      portENTER_CRITICAL(&readingsLock);
      transmissionAwaited = false;
      portEXIT_CRITICAL(&readingsLock);
    }
    if (!sent && !sendingCommand) {
      portENTER_CRITICAL(&readingsLock);
      readAwaited = false;
      readEligible = false;
      portEXIT_CRITICAL(&readingsLock);
    }
    bool meterScheduled = false;
    if (sent && sendingCommand) {
      portENTER_CRITICAL(&readingsLock);
      commandAwaited = true;
      sentDesired = desired;
      commandSequence = payload[1];
      readAwaited = false;
      reportPending = false;
      readPending = true;
      readAt = millis() + 1000;
      for (uint8_t i = 0; i < recordCount; ++i)
        if (electricityMeters[i] && records[i].endpoint == endpoint &&
            memcmp(records[i].ieee, ieee, 8) == 0) {
          meterReadings[i].requested = true;
          meterReadings[i].refreshAt = millis();
          meterReadings[i].retries = 0;
          meterScheduled = true;
        }
      if (meterScheduled && meteringEndpoint == endpoint && memcmp(meteringIeee, ieee, 8) == 0) {
        for (uint8_t i = 0; i < meteringDiagnosticCount; ++i)
          if (meteringDiagnostics[i].cluster == 0x0B04) {
            meteringPending &= ~(1U << i);
            meteringReadEligible &= ~(1U << i);
          }
        if (meteringReadStep == 0)
          meteringReadStep = meteringDiagnosticCount == 1 || !(meteringClusters & 2) ? 2 : 1;
      }
      portEXIT_CRITICAL(&readingsLock);
    }
    esp_zb_lock_release();
    if (meterScheduled)
      SUPLA_LOG_DEBUG("Zigbee Meter: t=%lu ms IEEE=%02X%02X%02X%02X%02X%02X%02X%02X EP=%u waiting for confirmation after TX=%s",
                      static_cast<unsigned long>(millis()), ieee[7], ieee[6], ieee[5], ieee[4],
                      ieee[3], ieee[2], ieee[1], ieee[0], endpoint, desired ? "ON" : "OFF");
    SUPLA_LOG_INFO("Zigbee Relay: t=%lu ms CH=%u NWK=0x%04X EP=%u TX=%s seq=%u SDK=%s elapsed=%lu ms",
                   static_cast<unsigned long>(sendStartedAt), channel.getChannelNumber(), nwk, endpoint,
                   sendingCommand ? (desired ? "ON" : "OFF") : "Read OnOff", payload[1],
                   sent ? "accepted" : "failed", static_cast<unsigned long>(millis() - sendStartedAt));
    if (sendingCommand) {
      commandPending = false;
      if (sent) {
        portENTER_CRITICAL(&readingsLock);
        const bool awaitingReport = commandAwaited;
        portEXIT_CRITICAL(&readingsLock);
        if (awaitingReport) {
          state = desired;
          channel.setNewValue(desired);
          channel.setStateOnline();
        }
      }
    }
    else readPending = false;
    if (!sent) {
      channel.setStateOffline();
      SUPLA_LOG_WARNING("Zigbee relay transmission failed: EP=%u", endpoint);
    }
  }
 private:
  void request(bool value, _supla_int_t duration) {
    if (duration) {
      SUPLA_LOG_WARNING("Zigbee relay: timed switching is not supported");
      return;
    }
    portENTER_CRITICAL(&readingsLock);
    desired = value;
    commandPending = true;
    commandAwaited = false;
    readAwaited = false;
    readEligible = false;
    reportPending = false;
    portEXIT_CRITICAL(&readingsLock);
    state = value;
    channel.setNewValue(value);
  }
  uint8_t ieee[8];
  uint8_t endpoint;
  bool enabled = true;
  bool desired = false, commandPending = false, reported = false, reportPending = false;
  bool readPending = true;
  uint32_t readAt = 0;
  bool readAwaited = false;
  bool readEligible = false;
  bool commandAwaited = false;
  bool transmissionAwaited = false;
  bool sentDesired = false;
  uint8_t commandSequence = 0;
  uint8_t readSequence = 0;
};
ZigbeeRelay *relays[kMaxSensors] = {};
class ZigbeeLighting : public Supla::Control::LightingPwmBase {
 public:
  ZigbeeLighting(const uint8_t address[8], uint8_t sourceEndpoint)
      : endpoint(sourceEndpoint) {
    memcpy(ieee, address, 8);
    channel.setFuncList(SUPLA_RGBW_BIT_FUNC_DIMMER_CCT_AND_RGB);
    channel.setDefaultFunction(SUPLA_CHANNELFNC_DIMMER_CCT_AND_RGB);
    setFadeEffectTime(0);
  }
  void onInit() override {
    LightingPwmBase::onInit();
    target = requested;
    whiteMode = target.whiteBrightness != 0;
    pendingCommands = (target.colorBrightness || target.whiteBrightness)
                          ? ColorCommand | LevelCommand | OnOffCommand : OnOffCommand;
    previousChannelFunction = channel.getDefaultFunction();
    armed = true;
    channel.setStateOffline();
  }
  void onLoadState() override {}
  void onSaveState() override {}
  void setRGBCCTValueOnDevice(uint32_t[5], int) override {
    if (!armed || memcmp(&target, &requested, sizeof(target)) == 0) return;
    const bool previousWhiteMode = whiteMode;
    const uint8_t previousBrightness = whiteMode ? target.whiteBrightness : target.colorBrightness;
    const bool colorChanged = target.red != requested.red || target.green != requested.green ||
                              target.blue != requested.blue || target.colorBrightness != requested.colorBrightness;
    const bool whiteChanged = target.whiteBrightness != requested.whiteBrightness ||
                              target.whiteTemperature != requested.whiteTemperature;
    if (colorChanged && requested.colorBrightness) whiteMode = false;
    else if (whiteChanged && requested.whiteBrightness) whiteMode = true;
    else if (!requested.whiteBrightness) whiteMode = false;
    else if (!requested.colorBrightness) whiteMode = true;
    const uint8_t brightness = whiteMode ? requested.whiteBrightness : requested.colorBrightness;
    if (!brightness) {
      pendingCommands = previousBrightness || pendingCommands ? OnOffCommand : 0;
    } else {
      if (!previousBrightness || whiteMode != previousWhiteMode) {
        pendingCommands |= ColorCommand | LevelCommand;
      } else {
        if (whiteMode ? target.whiteTemperature != requested.whiteTemperature :
                        target.red != requested.red || target.green != requested.green ||
                        target.blue != requested.blue)
          pendingCommands |= ColorCommand;
        if (brightness != previousBrightness) pendingCommands |= LevelCommand;
      }
      if (!previousBrightness) pendingCommands |= OnOffCommand;
    }
    target = requested;
    SUPLA_LOG_DEBUG("Zigbee Light request: t=%lu ms CH=%u EP=%u white=%u brightness=%u pending=0x%02X",
                    static_cast<unsigned long>(millis()), channel.getChannelNumber(),
                    endpoint, whiteMode, brightness, pendingCommands);
  }
  void deactivate() { armed = false; channel.setStateOffline(); }
  void attribute(uint16_t id, uint16_t value) {
    portENTER_CRITICAL(&readingsLock);
    if (id == 0x400A) capabilities = value;
    if (id == 0x400B && value && value != 0xFFFF) minimum = value;
    if (id == 0x400C && value && value != 0xFFFF) maximum = value;
    portEXIT_CRITICAL(&readingsLock);
  }
  void iterateAlways() override {
    if (!armed) return;
    LightingPwmBase::iterateAlways();
    if (!ZigbeeBridge::isReady() || (initialized && !pendingCommands)) return;
    uint16_t nwk = 0xFFFF;
    for (uint8_t i = 0; i < ZigbeeInterview::deviceCount(); ++i) {
      ZigbeeInterview::NetworkDevice device = {};
      if (ZigbeeInterview::getNetworkDevice(i, &device) && memcmp(device.ieee, ieee, 8) == 0 &&
          device.state != ZigbeeInterview::NetworkState::Left) nwk = device.nwk;
    }
    if (nwk == 0xFFFF || !esp_zb_lock_acquire(0)) return;
    static uint8_t sequence = 0;
    uint8_t payload[11] = {0x01, sequence++};
    uint16_t cluster = 0x0006;
    uint8_t length = 3;
    const bool white = whiteMode;
    const uint8_t brightness = white ? target.whiteBrightness : target.colorBrightness;
    if (!initialized) {
      cluster = 0x0300;
      uint8_t read[] = {0x00, payload[1], 0x00, 0x0A, 0x40, 0x0B, 0x40, 0x0C, 0x40};
      initialized = sendZclLocked(nwk, endpoint, cluster, read, sizeof(read));
      esp_zb_lock_release();
      return;
    }
    const uint8_t command = pendingCommands & ColorCommand ? ColorCommand :
                            pendingCommands & LevelCommand ? LevelCommand : OnOffCommand;
    if (!brightness || command == OnOffCommand) payload[2] = brightness ? 0x01 : 0x00;
    else if (command == LevelCommand) {
      cluster = 0x0008;
      payload[2] = 0x04;
      payload[3] = brightness * 254 / 100;
      length = 6;
    } else {
      cluster = 0x0300;
      uint16_t low, high, supported;
      portENTER_CRITICAL(&readingsLock);
      low = minimum; high = maximum; supported = capabilities;
      portEXIT_CRITICAL(&readingsLock);
      if (white && !(supported & 0x10)) {
        pendingCommands &= ~ColorCommand;
        esp_zb_lock_release();
        return;
      }
      if (white) {
        const uint16_t mired = low + (high > low ? (high - low) * (100 - target.whiteTemperature) / 100 : 0);
        payload[2] = 0x0A;
        payload[3] = mired; payload[4] = mired >> 8;
        length = 7;
      } else {
        const double r = target.red / 255.0, g = target.green / 255.0, b = target.blue / 255.0;
        if (supported & 0x08) {
          const double rr = r > 0.04045 ? pow((r + 0.055) / 1.055, 2.4) : r / 12.92;
          const double gg = g > 0.04045 ? pow((g + 0.055) / 1.055, 2.4) : g / 12.92;
          const double bb = b > 0.04045 ? pow((b + 0.055) / 1.055, 2.4) : b / 12.92;
          const double x = 0.4124564 * rr + 0.3575761 * gg + 0.1804375 * bb;
          const double y = 0.2126729 * rr + 0.7151522 * gg + 0.0721750 * bb;
          const double z = 0.0193339 * rr + 0.1191920 * gg + 0.9503041 * bb;
          const uint16_t cx = x + y + z > 0 ? x / (x + y + z) * 65535 : 0;
          const uint16_t cy = x + y + z > 0 ? y / (x + y + z) * 65535 : 0;
          payload[2] = 0x07;
          payload[3] = cx; payload[4] = cx >> 8;
          payload[5] = cy; payload[6] = cy >> 8;
          length = 9;
        } else if (supported & 1) {
          const double top = fmax(r, fmax(g, b)), bottom = fmin(r, fmin(g, b)), delta = top - bottom;
          double hue = delta == 0 ? 0 : top == r ? (g - b) / delta : top == g ? 2 + (b - r) / delta : 4 + (r - g) / delta;
          if (hue < 0) hue += 6;
          payload[2] = 0x06;
          payload[3] = hue * 254 / 6;
          payload[4] = top > 0 ? delta / top * 254 : 0;
          length = 7;
        } else {
          pendingCommands &= ~ColorCommand;
          esp_zb_lock_release();
          return;
        }
      }
    }
    if (command == ColorCommand && brightness) {
      // Override ExecuteIfOff so the selected RGB/CCT mode is set before ON.
      payload[length++] = 0x01;
      payload[length++] = 0x01;
    }
    const bool sent = sendZclLocked(nwk, endpoint, cluster, payload, length);
    SUPLA_LOG_INFO("Zigbee Light TX: t=%lu ms CH=%u NWK=0x%04X EP=%u cluster=0x%04X cmd=0x%02X seq=%u brightness=%u accepted=%u",
                   static_cast<unsigned long>(millis()), channel.getChannelNumber(),
                   nwk, endpoint, cluster, payload[2], payload[1], brightness, sent);
    if (sent) {
      pendingCommands &= ~command;
      if (!pendingCommands)
        channel.setNewValue(target.red, target.green, target.blue,
                            target.colorBrightness, target.whiteBrightness,
                            target.whiteTemperature);
    }
    esp_zb_lock_release();
  }
 private:
  uint8_t ieee[8];
  uint8_t endpoint;
  RequestedState target;
  bool whiteMode = false;
  static constexpr uint8_t ColorCommand = 1, LevelCommand = 2, OnOffCommand = 4;
  uint8_t pendingCommands = 0;
  bool armed = false, initialized = false;
  uint16_t capabilities = 0x19;
  uint16_t minimum = 153, maximum = 370;
};
ZigbeeLighting *lights[kMaxSensors] = {};

bool pairingAllowed = false;
bool pairingClosePending = false;
uint32_t pairingUntil = 0;
bool pairingDetected = false;
bool leavePending = false;
uint8_t leavingIeee[8] = {};

uint16_t suplaEvent(LocalEvent event) {
  switch (event) {
    case LocalEvent::SinglePress: return Supla::ON_CLICK_1;
    case LocalEvent::DoublePress: return Supla::ON_CLICK_2;
    case LocalEvent::Hold: return Supla::ON_HOLD;
    case LocalEvent::BinaryActive: return Supla::ON_TURN_ON;
    case LocalEvent::BinaryInactive: return Supla::ON_TURN_OFF;
  }
  return 0;
}

void dispatchLocalEvent(uint8_t recordIndex, LocalEvent event) {
  if (recordIndex < recordCount) localActions[localActionSlots[recordIndex]].runAction(suplaEvent(event));
}

bool hasLocalBindings() {
  for (uint8_t i = 0; i < recordCount; ++i)
    for (const auto &binding : records[i].localBindings)
      if (binding.command != ZigbeeBridge::LocalCommand::None) return true;
  return false;
}

void queueNetworkEvent(const NetworkEvent &event) {
  portENTER_CRITICAL(&networkLock);
  if (networkQueueCount < kNetworkQueueSize) {
    networkQueue[(networkQueueHead + networkQueueCount) % kNetworkQueueSize] = event;
    ++networkQueueCount;
  } else {
    ++networkEventsDropped;
  }
  portEXIT_CRITICAL(&networkLock);
}

void queueZigbeeEvent(const ZigbeeEvent &event) {
  portENTER_CRITICAL(&eventLock);
  if (eventQueueCount < kEventQueueSize) {
    eventQueue[(eventQueueHead + eventQueueCount) % kEventQueueSize] = event;
    ++eventQueueCount;
  } else {
    ++eventsDropped;
  }
  portEXIT_CRITICAL(&eventLock);
}

bool saveConfig();

void processNetworkEvents() {
  NetworkEvent event = {};
  for (uint8_t processed = 0; processed < kNetworkQueueSize; ++processed) {
    portENTER_CRITICAL(&networkLock);
    const bool available = networkQueueCount != 0;
    if (available) {
      event = networkQueue[networkQueueHead];
      networkQueueHead = (networkQueueHead + 1) % kNetworkQueueSize;
      --networkQueueCount;
    }
    portEXIT_CRITICAL(&networkLock);
    if (!available) break;
    if (event.type == NetworkEventType::Leave)
      ZigbeeInterview::onLeave(event.ieee);
    else {
      const uint8_t previousCount = ZigbeeInterview::deviceCount();
      if (!ZigbeeInterview::onAnnounce(event.ieee, event.nwk, event.flags))
        SUPLA_LOG_WARNING("Zigbee device registry full");
      else if (ZigbeeInterview::deviceCount() != previousCount && !saveConfig())
        SUPLA_LOG_WARNING("Zigbee network registry save failed");
    }
  }
  portENTER_CRITICAL(&networkLock);
  const uint16_t dropped = networkEventsDropped;
  networkEventsDropped = 0;
  portEXIT_CRITICAL(&networkLock);
  if (dropped) SUPLA_LOG_WARNING("Zigbee network events dropped: %u", dropped);
}

int findStoredProfile(const char *manufacturer, const char *model) {
  if (!manufacturer[0] || !model[0]) return -1;
  for (uint8_t i = 0; i < profileCount; ++i)
    if (strcmp(profiles[i].manufacturer, manufacturer) == 0 &&
        strcmp(profiles[i].model, model) == 0)
      return i;
  return -1;
}

BasicClientEndpoint::BasicClientEndpoint() : ZigbeeEP(2) {
  esp_zb_basic_cluster_cfg_t basic = {};
  basic.zcl_version = ESP_ZB_ZCL_BASIC_ZCL_VERSION_DEFAULT_VALUE;
  basic.power_source = ESP_ZB_ZCL_BASIC_POWER_SOURCE_DEFAULT_VALUE;
  _cluster_list = esp_zb_zcl_cluster_list_create();
  esp_zb_cluster_list_add_basic_cluster(
      _cluster_list, esp_zb_basic_cluster_create(&basic),
      ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
  esp_zb_cluster_list_add_basic_cluster(
      _cluster_list, esp_zb_zcl_attr_list_create(ESP_ZB_ZCL_CLUSTER_ID_BASIC),
      ESP_ZB_ZCL_CLUSTER_CLIENT_ROLE);
  _ep_config = {.endpoint = 2,
                .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
                .app_device_id = ESP_ZB_HA_SIMPLE_SENSOR_DEVICE_ID,
                .app_device_version = 0};
}

void BasicClientEndpoint::zbReadBasicCluster(const esp_zb_zcl_attribute_t *attribute) {
  if (!attribute || attribute->data.type != ESP_ZB_ZCL_ATTR_TYPE_CHAR_STRING ||
      !attribute->data.value ||
      (attribute->id != ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID &&
       attribute->id != ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID))
    return;
  const auto *value = static_cast<const uint8_t *>(attribute->data.value);
  const uint8_t length = value[0];
  ZigbeeInterview::onBasicAttribute(attribute->id, value + 1, length);
}

void leaveCallback(esp_zb_zdp_status_t status, void *) {
  if (status == ESP_ZB_ZDP_STATUS_SUCCESS) {
    NetworkEvent event = {};
    memcpy(event.ieee, leavingIeee, 8);
    event.type = NetworkEventType::Leave;
    queueNetworkEvent(event);
  } else
    SUPLA_LOG_WARNING("Zigbee device leave request failed: %u",
                      static_cast<unsigned>(status));
}

bool channelUsed(uint8_t number) {
  if (isLocalSuplaChannelConfigured(number)) return true;
  for (auto element = Supla::Element::begin(); element; element = element->next()) {
    if ((element->getChannel() && element->getChannel()->getChannelNumber() == number) ||
        (element->getSecondaryChannel() &&
         element->getSecondaryChannel()->getChannelNumber() == number))
      return true;
  }
  return false;
}

bool recordUsesChannel(uint8_t channel) {
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].channel == channel) return true;
  return false;
}

bool validChannelForType(uint8_t channel,
                         ZigbeeBridge::MeasurementType type) {
  return channel < SUPLA_CHANNELMAXCOUNT &&
         ((type >= ZigbeeBridge::MeasurementType::Temperature &&
           type <= ZigbeeBridge::MeasurementType::Kpop)
          || type == ZigbeeBridge::MeasurementType::Relay
          || type == ZigbeeBridge::MeasurementType::ElectricityMeter
          || type == ZigbeeBridge::MeasurementType::Lighting
          || type == ZigbeeBridge::MeasurementType::IasTamper
         );
}

bool supportsIasTamper(const SensorRecord &record, const Profile *storedProfiles,
                       uint8_t storedProfileCount) {
  if (record.measurementType != ZigbeeBridge::MeasurementType::VirtualBinary)
    return false;
  const Profile *profile = record.profileId < storedProfileCount
      ? &storedProfiles[record.profileId] : nullptr;
  const auto *definition = ZigbeeDefinitions::byProfileId(record.profileId);
  if (!profile && !definition) return false;
  return (profile ? profile->binaryDp : definition->binaryDp) == kIasZoneSource;
}

constexpr bool recordMatchesProfile(ZigbeeBridge::MeasurementType recordType,
                                    ZigbeeBridge::MeasurementType profileType,
                                    bool hasKpop) {
  return recordType == profileType ||
         (recordType == ZigbeeBridge::MeasurementType::Kpop &&
          profileType != ZigbeeBridge::MeasurementType::Kpop && hasKpop);
}

static_assert(recordMatchesProfile(ZigbeeBridge::MeasurementType::VirtualBinary,
                                   ZigbeeBridge::MeasurementType::VirtualBinary, false) &&
              recordMatchesProfile(ZigbeeBridge::MeasurementType::Kpop,
                                   ZigbeeBridge::MeasurementType::Kpop, false) &&
              recordMatchesProfile(ZigbeeBridge::MeasurementType::Kpop,
                                   ZigbeeBridge::MeasurementType::VirtualBinary, true) &&
              recordMatchesProfile(ZigbeeBridge::MeasurementType::Kpop,
                                   ZigbeeBridge::MeasurementType::Temperature, true) &&
              recordMatchesProfile(ZigbeeBridge::MeasurementType::Kpop,
                                   ZigbeeBridge::MeasurementType::Humidity, true) &&
              recordMatchesProfile(ZigbeeBridge::MeasurementType::Kpop,
                                   ZigbeeBridge::MeasurementType::TemperatureHumidity, true) &&
              !recordMatchesProfile(ZigbeeBridge::MeasurementType::Kpop,
                                    ZigbeeBridge::MeasurementType::VirtualBinary, false),
              "Zigbee primary and optional KPOP records must share a profile");

uint8_t freeChannel(ZigbeeBridge::MeasurementType type,
                    uint8_t excluded = 0xFF,
                    uint8_t secondExcluded = 0xFF) {
  if (type == ZigbeeBridge::MeasurementType::Lighting)
    return findLowestFreeSuplaChannel(BASE_RGBW);
  if (type == ZigbeeBridge::MeasurementType::ElectricityMeter)
    return findLowestFreeSuplaChannel(BASE_ELECTRICITY_METER);
  if (type == ZigbeeBridge::MeasurementType::Relay)
    return findLowestFreeSuplaChannel(BASE_RELAY);
  if (type == ZigbeeBridge::MeasurementType::ActionTrigger)
    return findLowestFreeSuplaChannel(BASE_BUTTON);
  if (type == ZigbeeBridge::MeasurementType::VirtualBinary ||
      type == ZigbeeBridge::MeasurementType::IasTamper)
    return findFreeSensorChannel(BASE_BINARY_SENSOR, 1, excluded, secondExcluded);
  if (type == ZigbeeBridge::MeasurementType::Kpop)
    return findFreeSensorChannel(BASE_KPOP, 1, excluded, secondExcluded);
  return findFreeSensorChannel(type == ZigbeeBridge::MeasurementType::Temperature
                                   ? BASE_TEMP : BASE_TEMP_HUMID,
                               1, excluded, secondExcluded);
}

bool loadConfig() {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return false;
  const int blobSize = cfg->getBlobSize(kZigbeeConfigKey);
  if (blobSize < 0) {
    configInitiallyMissing = true;
    return true;
  }
  if (blobSize < 4 || blobSize > static_cast<int>(kMaxConfigSize)) return false;
  uint8_t *data = new (std::nothrow) uint8_t[blobSize];
  if (!data) return false;
  if (!cfg->getBlob(kZigbeeConfigKey, reinterpret_cast<char *>(data), blobSize)) {
    delete[] data;
    return false;
  }
  ConfigBuffer file{data, static_cast<size_t>(blobSize)};
  uint8_t header[4] = {};
  const bool headerRead = file.read(header, sizeof(header)) == sizeof(header);
  if (headerRead && header[0] != kStorageVersion &&
      header[0] != 16 && header[0] != kSubDeviceStorageVersion &&
      header[0] != kLegacyStorageVersion) {
    delete[] data;
    recordCount = profileCount = 0;
    memset(buttonSignatures, 0, sizeof(buttonSignatures));
    ZigbeeInterview::clear();
    return false;
  }
  const bool legacyFormat = headerRead && header[0] == kLegacyStorageVersion;
  const bool validVersion = headerRead &&
      (header[0] == kStorageVersion || header[0] == 16 ||
       header[0] == kSubDeviceStorageVersion || legacyFormat);
  bool valid = validVersion &&
               header[1] <= kMaxSensors &&
               header[2] <= kMaxSensors &&
               header[3] <= ZigbeeInterview::kMaxDevices;
  struct LoadedConfig {
    SensorRecord records[kMaxSensors] = {};
    Profile profiles[kMaxSensors] = {};
    ZigbeeBridge::ButtonSignature buttonSignatures[kMaxSensors][3] = {};
    uint8_t recordCount = 0;
    uint8_t profileCount = 0;
  };
  LoadedConfig *loaded = valid ? new (std::nothrow) LoadedConfig : nullptr;
  if (valid && !loaded) valid = false;
  SensorRecord (&activeRecords)[kMaxSensors] = records;
  Profile (&activeProfiles)[kMaxSensors] = profiles;
  ZigbeeBridge::ButtonSignature (&activeButtonSignatures)[kMaxSensors][3] =
      buttonSignatures;
  uint8_t &activeRecordCount = recordCount;
  uint8_t &activeProfileCount = profileCount;
  if (!valid) {
    delete loaded;
    delete[] data;
    return false;
  }
  auto &records = loaded->records;
  auto &profiles = loaded->profiles;
  auto &buttonSignatures = loaded->buttonSignatures;
  uint8_t &recordCount = loaded->recordCount;
  uint8_t &profileCount = loaded->profileCount;
  size_t networkOffsets[ZigbeeInterview::kMaxDevices] = {};
  if (valid) {
    for (uint8_t i = 0; valid && i < header[1]; ++i) {
      SensorRecord record = {};
      valid = file.read(reinterpret_cast<uint8_t *>(&record), kBaseRecordSize) == kBaseRecordSize;
      if (valid && !legacyFormat)
        valid = file.read(&record.subDeviceId, 1) == 1;
      bool duplicateChannel = false;
      for (uint8_t j = 0; j < recordCount; ++j)
        duplicateChannel |= records[j].channel == record.channel;
      if (!valid || !record.endpoint || record.channel >= SUPLA_CHANNELMAXCOUNT ||
          (channelUsed(record.channel) && !recordUsesChannel(record.channel)) ||
          duplicateChannel ||
          !validChannelForType(record.channel, record.measurementType) ||
          (record.profileId >= header[2] &&
           record.profileId != kStandardProfile &&
           !ZigbeeDefinitions::byProfileId(record.profileId))) {
        valid = false;
        break;
      }
      records[recordCount++] = record;
    }
    if (valid && header[0] != kStorageVersion) {
      bool usedIds[UINT8_MAX + 1] = {};
      uint16_t nextId = UINT8_MAX;
      for (uint8_t i = 0; i < recordCount; ++i) {
        bool sameDevice = false;
        for (uint8_t j = 0; j < i; ++j) {
          if (memcmp(records[i].ieee, records[j].ieee, 8) == 0) {
            records[i].subDeviceId = records[j].subDeviceId;
            sameDevice = true;
            break;
          }
        }
        if (sameDevice) continue;
        while (nextId > 0 &&
               (usedIds[nextId] || !isZigbeeSubdeviceIdAvailable(nextId)))
          --nextId;
        if (!nextId) { valid = false; break; }
        records[i].subDeviceId = nextId;
        usedIds[nextId] = true;
        --nextId;
      }
    }
    for (uint8_t i = 0; valid && i < header[2]; ++i) {
      uint8_t sizes[2] = {};
      valid = file.read(&sizes[0], 1) == 1 && sizes[0] <= 32;
      if (!valid) break;
      Profile &profile = profiles[profileCount];
      valid = file.read(reinterpret_cast<uint8_t *>(profile.manufacturer), sizes[0]) == sizes[0] &&
              file.read(&sizes[1], 1) == 1 && sizes[1] <= 32;
      if (!valid) break;
      valid = file.read(reinterpret_cast<uint8_t *>(profile.model), sizes[1]) == sizes[1];
      uint8_t fields[6] = {};
      valid = valid && file.read(fields, sizeof(fields)) == sizeof(fields);
      if (!valid) break;
      profile.measurementType = static_cast<ZigbeeBridge::MeasurementType>(fields[0]);
      profile.temperature = {fields[1], fields[2]};
      profile.humidity = {fields[3], fields[4]};
      profile.batteryDp = fields[5];
      valid = profile.manufacturer[0] && profile.model[0] &&
              profile.measurementType >= ZigbeeBridge::MeasurementType::Temperature &&
              profile.measurementType <= ZigbeeBridge::MeasurementType::Kpop &&
              (profile.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
               profile.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary ||
               (!profile.temperature.dp ||
                profile.temperature.divisor == 1 || profile.temperature.divisor == 10 ||
                profile.temperature.divisor == 100)) &&
              (profile.measurementType == ZigbeeBridge::MeasurementType::Temperature ||
               profile.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary ||
               (!profile.humidity.dp ||
                profile.humidity.divisor == 1 || profile.humidity.divisor == 10 ||
                profile.humidity.divisor == 100));
      ++profileCount;
    }
    for (uint8_t i = 0; valid && i < header[3]; ++i) {
      networkOffsets[i] = file.position;
      uint8_t ieee[8] = {};
      uint8_t fields[3] = {};
      char manufacturer[33] = {};
      char model[33] = {};
      valid = file.read(ieee, sizeof(ieee)) == sizeof(ieee) &&
              file.read(fields, sizeof(fields)) == sizeof(fields) &&
              (fields[0] & 0x0F) <= ZigbeeInterview::kMaxEndpoints &&
              fields[1] <= 32 && fields[2] <= 32;
      if (!valid) break;
      valid = file.read(reinterpret_cast<uint8_t *>(manufacturer), fields[1]) == fields[1] &&
              file.read(reinterpret_cast<uint8_t *>(model), fields[2]) == fields[2];
      for (uint8_t j = 0; valid && j < i; ++j)
        valid = memcmp(data + networkOffsets[j], ieee, sizeof(ieee)) != 0;
    }
    if (valid) {
      uint8_t extensionCount = 0;
      valid = file.read(&extensionCount, 1) == 1 &&
              extensionCount <= 6 * kMaxSensors;
      for (uint8_t i = 0; valid && i < extensionCount; ++i) {
        uint8_t extension[3] = {};
        valid = file.read(extension, sizeof(extension)) == sizeof(extension);
        if (!valid) break;
        if (extension[1] == kBinaryProfileTag &&
                   (extension[2] == 3 || extension[2] == 4) &&
                   extension[0] < profileCount &&
                   profiles[extension[0]].binaryDp == 0) {
          valid = file.read(&profiles[extension[0]].binaryDp, 1) == 1;
          if (valid) {
            uint8_t function[2] = {};
            valid = file.read(function, sizeof(function)) == sizeof(function);
            if (valid)
              profiles[extension[0]].binaryFunction =
                  function[0] | (static_cast<uint16_t>(function[1]) << 8);
          }
          if (valid && extension[2] == 4) {
            auto &profile = profiles[extension[0]];
            valid = file.read(&profile.addTamper, 1) == 1 &&
                    profile.addTamper == 1 && profile.binaryDp == kIasZoneSource;
          }
        } else if (extension[1] == kKpopProfileTag &&
                   (extension[2] == 3 || extension[2] == 6) &&
                   extension[0] < profileCount &&
                   profiles[extension[0]].kpop.dp == 0 &&
                   profiles[extension[0]].kpopCluster == 0) {
          auto &profile = profiles[extension[0]];
          if (extension[2] == 3) {
            uint8_t fields[3] = {};
            valid = file.read(fields, sizeof(fields)) == sizeof(fields);
            if (valid) {
              profile.kpop = {fields[0], fields[1]};
              profile.kpopUnit = fields[2];
              valid = fields[2] <= 3;
            }
          } else {
            uint8_t fields[6] = {};
            valid = file.read(fields, sizeof(fields)) == sizeof(fields);
            if (valid) {
              profile.kpopCluster = fields[0] | (fields[1] << 8);
              profile.kpopAttribute = fields[2] | (fields[3] << 8);
              profile.kpop.divisor = fields[4];
              profile.kpopUnit = fields[5];
              valid = fields[5] <= 3;
            }
          }
        } else if (extension[1] == kLocalBindingTag && extension[2] == 6 &&
                   extension[0] < recordCount &&
                   (records[extension[0]].measurementType ==
                        ZigbeeBridge::MeasurementType::ActionTrigger ||
                    records[extension[0]].measurementType ==
                        ZigbeeBridge::MeasurementType::VirtualBinary)) {
          auto &bindings = records[extension[0]].localBindings;
          valid = file.read(reinterpret_cast<uint8_t *>(bindings),
                            sizeof(bindings)) == sizeof(bindings);
          for (const auto &binding : bindings)
            if (binding.command > ZigbeeBridge::LocalCommand::Toggle ||
                (binding.command != ZigbeeBridge::LocalCommand::None &&
                 binding.targetChannel >= SUPLA_CHANNELMAXCOUNT))
              valid = false;
        } else if (extension[1] == kButtonSignatureTag &&
                   extension[0] < recordCount && extension[2] >= 6 &&
                   extension[2] <= 30 &&
                   records[extension[0]].measurementType ==
                       ZigbeeBridge::MeasurementType::ActionTrigger &&
                   records[extension[0]].profileId == kStandardProfile) {
          uint8_t fields[6] = {};
          valid = file.read(fields, sizeof(fields)) == sizeof(fields) &&
                  fields[0] < 3 && fields[1] == records[extension[0]].endpoint &&
                  fields[5] <= 24 &&
                  extension[2] == 6 + fields[5] &&
                  !buttonSignatures[extension[0]][fields[0]].enabled;
          if (valid) {
            auto &signature = buttonSignatures[extension[0]][fields[0]];
            signature.endpoint = fields[1];
            signature.cluster = fields[2] | (static_cast<uint16_t>(fields[3]) << 8);
            signature.command = fields[4];
            signature.length = fields[5];
            valid = file.read(signature.payload, signature.length) == signature.length;
            signature.enabled = valid;
          }
        } else {
          valid = false;
        }
      }
    }
    for (uint8_t i = 0; valid && i < profileCount; ++i) {
      const Profile &profile = profiles[i];
      valid = (profile.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary)
                  == (profile.binaryDp != 0);
      if (valid && profile.measurementType == ZigbeeBridge::MeasurementType::Kpop)
        valid = profile.kpop.dp || profile.kpopCluster;
      if (valid && (profile.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary ||
                    profile.binaryDp)) {
        Supla::BinarySensorChannel binaryChannel;
        valid = binaryChannel.isFunctionValid(profile.binaryFunction);
      }
      if (valid && (profile.kpop.dp || profile.kpopCluster))
        valid = (profile.kpop.divisor == 1 || profile.kpop.divisor == 10 ||
                 profile.kpop.divisor == 100) &&
                (profile.kpopCluster != 0x0400 || profile.kpopUnit == 1) &&
                !(profile.kpop.dp && profile.kpopCluster) &&
                (!profile.kpop.dp ||
                 (profile.kpop.dp != profile.temperature.dp &&
                  profile.kpop.dp != profile.humidity.dp &&
                  profile.kpop.dp != profile.binaryDp &&
                  profile.kpop.dp != profile.batteryDp)) &&
                (!profile.kpopCluster ||
                 (profile.kpopCluster != 0x0001 &&
                  profile.kpopCluster != 0x0006 &&
                  (profile.kpopCluster != 0x0400 ||
                   profile.kpopAttribute != 0) &&
                  profile.kpopCluster != 0x0406 &&
                  profile.kpopCluster != 0x0500 &&
                  profile.kpopCluster != 0x0702 &&
                  profile.kpopCluster != 0x0B04));
    }
    for (uint8_t i = 0; valid && i < recordCount; ++i) {
      const SensorRecord &record = records[i];
      if (record.measurementType == ZigbeeBridge::MeasurementType::IasTamper) {
        bool hasParent = false;
        for (uint8_t j = 0; j < recordCount; ++j) {
          const SensorRecord &parent = records[j];
          if (parent.profileId == record.profileId &&
              parent.endpoint == record.endpoint &&
              memcmp(parent.ieee, record.ieee, 8) == 0 &&
              supportsIasTamper(parent, profiles, profileCount)) {
            hasParent = true;
            break;
          }
        }
        valid = hasParent;
        if (valid && record.profileId < profileCount)
          profiles[record.profileId].addTamper = 1;
        continue;
      }
      if (record.measurementType == ZigbeeBridge::MeasurementType::VirtualBinary) {
        const auto *definition = ZigbeeDefinitions::byProfileId(record.profileId);
        const bool profileValid = record.profileId < profileCount
                                      ? profiles[record.profileId].measurementType ==
                                            ZigbeeBridge::MeasurementType::VirtualBinary ||
                                            profiles[record.profileId].binaryDp != 0
                                      : definition && (definition->measurementType ==
                                            ZigbeeBridge::MeasurementType::VirtualBinary ||
                                            definition->binaryDp != 0);
        valid = valid && profileValid;
      }
      const auto *definition = ZigbeeDefinitions::byProfileId(record.profileId);
      const bool hasKpop = record.measurementType !=
                                    ZigbeeBridge::MeasurementType::Kpop &&
                                (record.profileId < profileCount
                                     ? (profiles[record.profileId].kpop.dp != 0 ||
                                        profiles[record.profileId].kpopCluster != 0)
                                     : definition && definition->kpop.dp != 0);
      bool hasSeparateKpop = false;
      if (hasKpop)
        for (uint8_t j = 0; j < recordCount; ++j)
          hasSeparateKpop |= records[j].measurementType ==
                                ZigbeeBridge::MeasurementType::Kpop &&
                             records[j].endpoint == record.endpoint &&
                             memcmp(records[j].ieee, record.ieee, 8) == 0;
      valid = valid && (!hasKpop || hasSeparateKpop);
      if (record.profileId < profileCount) {
        const Profile &profile = profiles[record.profileId];
        valid = valid && recordMatchesProfile(
            record.measurementType, profile.measurementType,
            profile.kpop.dp || profile.kpopCluster);
      }
    }
    valid = valid && !file.available();
  }
  if (!valid) {
    delete loaded;
    delete[] data;
    return false;
  }
  ZigbeeInterview::clear();
  for (uint8_t i = 0; i < header[3]; ++i) {
    const uint8_t *network = data + networkOffsets[i];
    const uint8_t endpointCount = network[8] & 0x0F;
    const uint8_t signature = network[8] >> 4;
    const uint8_t manufacturerSize = network[9];
    const uint8_t modelSize = network[10];
    char manufacturer[33] = {};
    char model[33] = {};
    memcpy(manufacturer, network + 11, manufacturerSize);
    memcpy(model, network + 11 + manufacturerSize, modelSize);
    ZigbeeInterview::restore(network, manufacturer, model,
                             endpointCount, signature);
  }
  portENTER_CRITICAL(&readingsLock);
  memcpy(activeRecords, records, sizeof(activeRecords));
  memcpy(activeProfiles, profiles, sizeof(activeProfiles));
  memcpy(activeButtonSignatures, buttonSignatures,
         sizeof(activeButtonSignatures));
  configNeedsMigration = header[0] != kStorageVersion;
  activeRecordCount = recordCount;
  activeProfileCount = profileCount;
  memset(latest, 0, sizeof(latest));
  memset(pending, 0, sizeof(pending));
  portEXIT_CRITICAL(&readingsLock);
  delete loaded;
  delete[] data;
  return true;
}

bool saveConfig() {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg || !configWritable) return false;
  if (configInitiallyMissing && cfg->getBlobSize(kZigbeeConfigKey) >= 0) {
    configWritable = false;
    SUPLA_LOG_ERROR("Zigbee config appeared after startup; restart to load it");
    return false;
  }
  bool usedSubDeviceIds[UINT8_MAX + 1] = {};
  for (uint8_t i = 0; i < recordCount; ++i) {
    if (records[i].subDeviceId) {
      for (uint8_t j = 0; j < i; ++j) {
        if (records[j].subDeviceId == records[i].subDeviceId &&
            memcmp(records[j].ieee, records[i].ieee, 8) != 0) return false;
      }
      usedSubDeviceIds[records[i].subDeviceId] = true;
    }
  }
  uint16_t nextSubDeviceId = UINT8_MAX;
  for (uint8_t i = 0; i < recordCount; ++i) {
    if (records[i].subDeviceId) continue;
    for (uint8_t j = 0; j < i; ++j) {
      if (memcmp(records[i].ieee, records[j].ieee, 8) == 0) {
        records[i].subDeviceId = records[j].subDeviceId;
        break;
      }
    }
    if (records[i].subDeviceId) continue;
    while (nextSubDeviceId > 0 &&
           (usedSubDeviceIds[nextSubDeviceId] ||
            !isZigbeeSubdeviceIdAvailable(nextSubDeviceId))) {
      --nextSubDeviceId;
    }
    if (nextSubDeviceId == 0) return false;
    records[i].subDeviceId = nextSubDeviceId;
    usedSubDeviceIds[nextSubDeviceId] = true;
    --nextSubDeviceId;
  }
  uint8_t *data = new (std::nothrow) uint8_t[kMaxConfigSize];
  if (!data) return false;
  ConfigBuffer file{data, kMaxConfigSize};
  bool valid = true;
  {
    const uint8_t networkCount = ZigbeeInterview::deviceCount();
    uint8_t header[] = {kStorageVersion, recordCount, profileCount,
                        networkCount};
    valid = file.write(header, sizeof(header)) == sizeof(header);
    for (uint8_t i = 0; valid && i < recordCount; ++i)
      valid = file.write(reinterpret_cast<const uint8_t *>(&records[i]),
                         kBaseRecordSize) == kBaseRecordSize &&
              file.write(records[i].subDeviceId) == 1;
    for (uint8_t i = 0; valid && i < profileCount; ++i) {
      const auto &profile = profiles[i];
      const uint8_t manufacturerSize = strlen(profile.manufacturer);
      const uint8_t modelSize = strlen(profile.model);
      uint8_t fields[] = {static_cast<uint8_t>(profile.measurementType),
                          profile.temperature.dp, profile.temperature.divisor,
                          profile.humidity.dp, profile.humidity.divisor,
                          profile.batteryDp};
      valid = file.write(manufacturerSize) == 1 &&
              file.write(reinterpret_cast<const uint8_t *>(profile.manufacturer), manufacturerSize) == manufacturerSize &&
              file.write(modelSize) == 1 &&
              file.write(reinterpret_cast<const uint8_t *>(profile.model), modelSize) == modelSize &&
              file.write(fields, sizeof(fields)) == sizeof(fields);
    }
    for (uint8_t i = 0; valid && i < networkCount; ++i) {
      ZigbeeInterview::NetworkDevice device = {};
      ZigbeeInterview::Info info = {};
      valid = ZigbeeInterview::getNetworkDevice(i, &device) &&
              ZigbeeInterview::get(device.ieee, &info);
      if (!valid) break;
      const uint8_t manufacturerSize = strlen(info.manufacturer);
      const uint8_t modelSize = strlen(info.model);
      const uint8_t fields[] = {
          static_cast<uint8_t>(info.endpointCount | ((info.signature & 0x0F) << 4)),
          manufacturerSize, modelSize};
      valid = file.write(device.ieee, sizeof(device.ieee)) == sizeof(device.ieee) &&
              file.write(fields, sizeof(fields)) == sizeof(fields) &&
              file.write(reinterpret_cast<const uint8_t *>(info.manufacturer), manufacturerSize) == manufacturerSize &&
              file.write(reinterpret_cast<const uint8_t *>(info.model), modelSize) == modelSize;
    }
    uint8_t extensionCount = 0;
    for (uint8_t i = 0; i < profileCount; ++i)
      if (profiles[i].measurementType == ZigbeeBridge::MeasurementType::VirtualBinary ||
          profiles[i].binaryDp)
        ++extensionCount;
    for (uint8_t i = 0; i < profileCount; ++i)
      if (profiles[i].kpop.dp || profiles[i].kpopCluster) ++extensionCount;
    for (uint8_t i = 0; i < recordCount; ++i)
      if (records[i].measurementType == ZigbeeBridge::MeasurementType::ActionTrigger ||
          records[i].measurementType == ZigbeeBridge::MeasurementType::VirtualBinary) {
        const auto &bindings = records[i].localBindings;
        if (bindings[0].command != ZigbeeBridge::LocalCommand::None ||
            bindings[1].command != ZigbeeBridge::LocalCommand::None ||
            bindings[2].command != ZigbeeBridge::LocalCommand::None)
          ++extensionCount;
      }
    for (uint8_t i = 0; i < recordCount; ++i)
      if (records[i].measurementType == ZigbeeBridge::MeasurementType::ActionTrigger &&
          records[i].profileId == kStandardProfile)
        for (uint8_t event = 0; event < 3; ++event)
          if (buttonSignatures[i][event].enabled) ++extensionCount;
    if (valid) valid = file.write(extensionCount) == 1;
    for (uint8_t i = 0; valid && i < profileCount; ++i) {
      if (profiles[i].measurementType != ZigbeeBridge::MeasurementType::VirtualBinary &&
          !profiles[i].binaryDp)
        continue;
      const uint8_t extension[] = {
          i, kBinaryProfileTag, static_cast<uint8_t>(3 + profiles[i].addTamper),
          profiles[i].binaryDp,
          static_cast<uint8_t>(profiles[i].binaryFunction),
          static_cast<uint8_t>(profiles[i].binaryFunction >> 8)};
      valid = file.write(extension, sizeof(extension)) == sizeof(extension);
      if (valid && profiles[i].addTamper) valid = file.write(1) == 1;
    }
    for (uint8_t i = 0; valid && i < profileCount; ++i) {
      if (!profiles[i].kpop.dp && !profiles[i].kpopCluster) continue;
      if (profiles[i].kpopCluster) {
        const uint8_t extension[] = {
            i, kKpopProfileTag, 6,
            static_cast<uint8_t>(profiles[i].kpopCluster),
            static_cast<uint8_t>(profiles[i].kpopCluster >> 8),
            static_cast<uint8_t>(profiles[i].kpopAttribute),
            static_cast<uint8_t>(profiles[i].kpopAttribute >> 8),
            profiles[i].kpop.divisor,
            profiles[i].kpopUnit};
        valid = file.write(extension, sizeof(extension)) == sizeof(extension);
      } else {
        const uint8_t extension[] = {i, kKpopProfileTag, 3,
                                     profiles[i].kpop.dp,
                                     profiles[i].kpop.divisor,
                                     profiles[i].kpopUnit};
        valid = file.write(extension, sizeof(extension)) == sizeof(extension);
      }
    }
    for (uint8_t i = 0; valid && i < recordCount; ++i) {
      if (records[i].measurementType != ZigbeeBridge::MeasurementType::ActionTrigger &&
          records[i].measurementType != ZigbeeBridge::MeasurementType::VirtualBinary)
        continue;
      const auto &bindings = records[i].localBindings;
      if (bindings[0].command == ZigbeeBridge::LocalCommand::None &&
          bindings[1].command == ZigbeeBridge::LocalCommand::None &&
          bindings[2].command == ZigbeeBridge::LocalCommand::None)
        continue;
      const uint8_t extension[] = {
          i, kLocalBindingTag, sizeof(bindings),
          bindings[0].targetChannel, static_cast<uint8_t>(bindings[0].command),
          bindings[1].targetChannel, static_cast<uint8_t>(bindings[1].command),
          bindings[2].targetChannel, static_cast<uint8_t>(bindings[2].command)};
      valid = file.write(extension, sizeof(extension)) == sizeof(extension);
    }
    for (uint8_t i = 0; valid && i < recordCount; ++i) {
      if (records[i].measurementType != ZigbeeBridge::MeasurementType::ActionTrigger ||
          records[i].profileId != kStandardProfile) continue;
      for (uint8_t event = 0; valid && event < 3; ++event) {
        const auto &signature = buttonSignatures[i][event];
        if (!signature.enabled) continue;
        const uint8_t fields[] = {
            i, kButtonSignatureTag, static_cast<uint8_t>(6 + signature.length),
            event, signature.endpoint, static_cast<uint8_t>(signature.cluster),
            static_cast<uint8_t>(signature.cluster >> 8), signature.command,
            signature.length};
        valid = file.write(fields, sizeof(fields)) == sizeof(fields) &&
                file.write(signature.payload, signature.length) == signature.length;
      }
    }
  }
  if (valid) {
    uint8_t *readback = new (std::nothrow) uint8_t[file.position];
    valid = readback != nullptr;
    if (valid) {
      valid = cfg->setBlob(kZigbeeConfigKey,
                           reinterpret_cast<const char *>(data), file.position);
      if (valid) configInitiallyMissing = false;
      valid = valid && cfg->getBlobSize(kZigbeeConfigKey) ==
                  static_cast<int>(file.position) &&
              cfg->getBlob(kZigbeeConfigKey,
                           reinterpret_cast<char *>(readback), file.position) &&
              memcmp(data, readback, file.position) == 0;
      if (valid) cfg->saveWithDelay(5000);
    }
    if (!valid) SUPLA_LOG_ERROR("Zigbee config blob persistence verification failed");
    delete[] readback;
  }
  delete[] data;
  return valid;
}

void commitConfigBeforeRestart() {
  if (auto *cfg = Supla::Storage::ConfigInstance()) cfg->commit();
}

int findRecord(const uint8_t ieee[8], uint8_t sourceEndpoint) {
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].endpoint == sourceEndpoint &&
        memcmp(records[i].ieee, ieee, 8) == 0)
      return i;
  return -1;
}

int findRecord(const uint8_t ieee[8], uint8_t sourceEndpoint,
               ZigbeeBridge::MeasurementType type) {
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].endpoint == sourceEndpoint &&
        records[i].measurementType == type && memcmp(records[i].ieee, ieee, 8) == 0)
      return i;
  return -1;
}

bool acceptsMeasurementSource(const SensorRecord &record,
                              ZigbeeBridge::MeasurementType capability,
                              uint8_t dp, uint16_t cluster,
                              uint16_t attribute) {
  const Profile *profile = record.profileId < profileCount
                               ? &profiles[record.profileId] : nullptr;
  const auto *definition = profile ? nullptr
      : ZigbeeDefinitions::byProfileId(record.profileId);
  if (capability == ZigbeeBridge::MeasurementType::Temperature ||
      capability == ZigbeeBridge::MeasurementType::Humidity) {
    const bool temperature = capability == ZigbeeBridge::MeasurementType::Temperature;
    const uint8_t configuredDp = profile
        ? (temperature ? profile->temperature.dp : profile->humidity.dp)
        : definition
            ? (temperature ? definition->temperature.dp : definition->humidity.dp) : 0;
    return dp ? configuredDp == dp
              : configuredDp == 0 && cluster == (temperature ? 0x0402 : 0x0405) &&
                    attribute == 0;
  }
  if (capability == ZigbeeBridge::MeasurementType::VirtualBinary) {
    const uint8_t configuredDp = profile ? profile->binaryDp
                                 : definition ? definition->binaryDp : 0;
    return dp ? configuredDp == dp && dp != 0xFF && dp != kIasZoneSource
              : ((configuredDp == 0 || configuredDp == 0xFF) &&
                 ((cluster == 0x0406 && attribute == 0)
#ifdef SUPLA_ZIGBEE_GENERIC
                  || (profile && cluster == 0x0500 && attribute == 0x0002)
#endif
                  )) ||
                    (configuredDp == kIasZoneSource && cluster == 0x0500 &&
                     attribute == 0x0002);
  }
  if (capability == ZigbeeBridge::MeasurementType::Kpop) {
    if (profile)
      return dp ? profile->kpop.dp == dp && profile->kpopCluster == 0
                : profile->kpopCluster != 0 && profile->kpopCluster == cluster &&
                      profile->kpopAttribute == attribute;
    return dp && definition && definition->kpop.dp == dp;
  }
  return false;
}

void queueReading(float value, bool isTemperature, uint8_t sourceEndpoint,
                  esp_zb_zcl_addr_t source, uint8_t sourceDp = 0) {
  if (sourceEndpoint == 0 || !std::isfinite(value) ||
      (isTemperature ? (value < -100 || value > 100) : (value < 0 || value > 100)))
    return;
  uint8_t ieee[8] = {};
  if (source.addr_type == ESP_ZB_ZCL_ADDR_TYPE_SHORT) {
    if (esp_zb_ieee_address_by_short(source.u.short_addr, ieee) != ESP_OK) return;
  } else if (source.addr_type == ESP_ZB_ZCL_ADDR_TYPE_IEEE) {
    memcpy(ieee, source.u.ieee_addr, sizeof(ieee));
  } else {
    return;
  }

  const auto capability = isTemperature
      ? ZigbeeBridge::MeasurementType::Temperature
      : ZigbeeBridge::MeasurementType::Humidity;
  bool accepted = false;
  portENTER_CRITICAL(&readingsLock);
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].endpoint == sourceEndpoint &&
        memcmp(records[i].ieee, ieee, sizeof(ieee)) == 0 &&
        (records[i].measurementType == capability ||
         records[i].measurementType ==
             ZigbeeBridge::MeasurementType::TemperatureHumidity) &&
        acceptsMeasurementSource(records[i], capability, sourceDp,
                                 isTemperature ? 0x0402 : 0x0405, 0)) {
      accepted = true;
      if (isTemperature) {
        latest[i].temperature = value;
        latest[i].hasTemperature = true;
      } else {
        latest[i].humidity = value;
        latest[i].hasHumidity = true;
      }
      break;
    }
  if (discoveryPresent && discovered.endpoint == sourceEndpoint &&
      memcmp(discovered.ieee, ieee, sizeof(ieee)) == 0) {
    if (isTemperature) {
      discovered.temperature = value;
      discovered.hasTemperature = true;
    } else {
      discovered.humidity = value;
      discovered.hasHumidity = true;
    }
  }
  if (!accepted) {
    portEXIT_CRITICAL(&readingsLock);
    return;
  }
  int slot = -1;
  for (uint8_t i = 0; i < kMaxSensors; ++i)
    if (pending[i].occupied && pending[i].endpoint == sourceEndpoint &&
        memcmp(pending[i].ieee, ieee, sizeof(ieee)) == 0) {
      slot = i;
      break;
    }
  if (slot < 0)
    for (uint8_t i = 0; i < kMaxSensors; ++i)
      if (!pending[i].occupied) {
        slot = i;
        pending[i] = {};
        memcpy(pending[i].ieee, ieee, sizeof(ieee));
        pending[i].endpoint = sourceEndpoint;
        pending[i].occupied = true;
        break;
      }
  if (slot >= 0) {
    if (isTemperature) {
      pending[slot].temperature = value;
      pending[slot].hasTemperature = true;
    } else {
      pending[slot].humidity = value;
      pending[slot].hasHumidity = true;
    }
  }
  portEXIT_CRITICAL(&readingsLock);
}

bool isOpeningSensorFunction(int32_t function) {
  switch (function) {
    case SUPLA_CHANNELFNC_OPENINGSENSOR_GATEWAY:
    case SUPLA_CHANNELFNC_OPENINGSENSOR_GATE:
    case SUPLA_CHANNELFNC_OPENINGSENSOR_GARAGEDOOR:
    case SUPLA_CHANNELFNC_OPENINGSENSOR_DOOR:
    case SUPLA_CHANNELFNC_OPENINGSENSOR_ROLLERSHUTTER:
    case SUPLA_CHANNELFNC_OPENINGSENSOR_ROOFWINDOW:
    case SUPLA_CHANNELFNC_OPENINGSENSOR_WINDOW:
      return true;
    default:
      return false;
  }
}

void queueMeasurement(double value, bool isBinary, uint8_t endpoint,
                      const uint8_t ieee[8], uint8_t sourceDp = 0,
                      uint16_t sourceCluster = 0,
                      uint16_t sourceAttribute = 0) {
  const bool externalTamper = isBinary && sourceCluster == kCoolkitTamperCluster &&
                              sourceAttribute == kCoolkitTamperAttribute;
  bool useIasTamper = false;
  const bool hasIasStatus = isBinary && sourceCluster == 0x0500 &&
                            sourceAttribute == 0x0002;
  const uint16_t zoneStatus = hasIasStatus ? static_cast<uint16_t>(value) : 0;
  if (hasIasStatus) value = (zoneStatus & kIasAlarmMask) ? 0 : 1;
  if (!endpoint || !ieee || !std::isfinite(value) ||
      (isBinary && (value < 0 || value > 1))) return;
  bool binaryChanged = false;
  bool accepted = false;
  bool binaryActive = value == 0;
  portENTER_CRITICAL(&readingsLock);
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].endpoint == endpoint &&
        memcmp(records[i].ieee, ieee, 8) == 0 &&
        records[i].measurementType == (isBinary
            ? ZigbeeBridge::MeasurementType::VirtualBinary
            : ZigbeeBridge::MeasurementType::Kpop) &&
        (externalTamper || acceptsMeasurementSource(records[i], records[i].measurementType,
                                 sourceDp, sourceCluster, sourceAttribute))) {
      accepted = true;
      if (externalTamper) {
        latest[i].hasExternalTamper = true;
        break;
      }
      useIasTamper = hasIasStatus && !latest[i].hasExternalTamper;
      if (isBinary) {
        binaryActive = (value == 0) !=
            (sourceCluster == 0x0500 && binarySensors[i] &&
             isOpeningSensorFunction(binarySensors[i]->getChannel()->getDefaultFunction()));
        binaryChanged = !latest[i].hasBinary || latest[i].binary != binaryActive;
        latest[i].binary = binaryActive;
        latest[i].hasBinary = true;
      } else {
        latest[i].kpop = value;
        latest[i].hasKpop = true;
      }
      break;
    }
  if (discoveryPresent && discovered.endpoint == endpoint &&
      memcmp(discovered.ieee, ieee, 8) == 0) {
    if (externalTamper) {
      discovered.hasExternalTamper = true;
      discovered.externalTamper = value != 0;
    } else if (isBinary) {
      discovered.binary = value == 0;
      discovered.hasBinary = true;
    } else {
      discovered.kpop = value;
      discovered.hasKpop = true;
    }
  }
  if (!accepted) {
    portEXIT_CRITICAL(&readingsLock);
    return;
  }
  int slot = -1;
  for (uint8_t i = 0; i < kMaxSensors; ++i)
    if (pending[i].occupied && pending[i].endpoint == endpoint &&
        memcmp(pending[i].ieee, ieee, 8) == 0) {
      slot = i;
      break;
    }
  if (slot < 0)
    for (uint8_t i = 0; i < kMaxSensors; ++i)
      if (!pending[i].occupied) {
        slot = i;
        pending[i] = {};
        memcpy(pending[i].ieee, ieee, 8);
        pending[i].endpoint = endpoint;
        pending[i].occupied = true;
        break;
      }
  if (slot >= 0) {
    if (externalTamper) {
      pending[slot].hasIasStatus = true;
      pending[slot].tamper = value != 0;
    } else if (isBinary) {
      pending[slot].binary = binaryActive;
      pending[slot].hasBinary = true;
      if (useIasTamper) {
        pending[slot].hasIasStatus = true;
        pending[slot].tamper = (zoneStatus & kIasTamperMask) != 0;
      }
    } else {
      pending[slot].kpop = value;
      pending[slot].hasKpop = true;
    }
  }
  portEXIT_CRITICAL(&readingsLock);
  if (binaryChanged) {
    ZigbeeEvent event = {};
    memcpy(event.ieee, ieee, sizeof(event.ieee));
    event.endpoint = endpoint;
    event.event = value == 0 ? LocalEvent::BinaryActive
                             : LocalEvent::BinaryInactive;
    queueZigbeeEvent(event);
  }
}

void queueBattery(uint8_t level, uint8_t endpoint, const uint8_t ieee[8]) {
  portENTER_CRITICAL(&readingsLock);
  if (discoveryPresent && memcmp(discovered.ieee, ieee, 8) == 0) {
    discovered.batteryLevel = level;
    discovered.hasBattery = level <= 100;
    discovered.invalidBattery = level > 100;
  }
  if (level > 100) {
    portEXIT_CRITICAL(&readingsLock);
    return;
  }
  bool matched = false;
  for (uint8_t i = 0; i < recordCount; ++i) {
    if (records[i].endpoint != endpoint || memcmp(records[i].ieee, ieee, 8) != 0)
      continue;
    matched = true;
    latest[i].batteryLevel = level;
    latest[i].hasBattery = true;
  }
  if (matched) {
    for (uint8_t slot = 0; slot < kMaxSensors; ++slot) {
      if (!pending[slot].occupied) continue;
      if (pending[slot].endpoint == endpoint &&
          memcmp(pending[slot].ieee, ieee, 8) == 0) {
        pending[slot].batteryLevel = level;
        pending[slot].hasBattery = true;
        portEXIT_CRITICAL(&readingsLock);
        return;
      }
    }
    for (uint8_t slot = 0; slot < kMaxSensors; ++slot) {
      if (pending[slot].occupied) continue;
      pending[slot] = {};
      memcpy(pending[slot].ieee, ieee, 8);
      pending[slot].endpoint = endpoint;
      pending[slot].batteryLevel = level;
      pending[slot].hasBattery = true;
      pending[slot].occupied = true;
      break;
    }
  }
  portEXIT_CRITICAL(&readingsLock);
}

void receiveKpopZcl(const uint8_t ieee[8], uint8_t sourceEndpoint,
                    uint16_t cluster, uint16_t attribute, uint8_t datatype,
                    int32_t raw) {
  ZigbeeBridge::Source source = {};
  portENTER_CRITICAL(&readingsLock);
  if (discoveryPresent && discovered.endpoint == sourceEndpoint &&
      memcmp(discovered.ieee, ieee, 8) == 0) {
    uint8_t slot = discovered.zclValueCount;
    for (uint8_t i = 0; i < discovered.zclValueCount; ++i)
      if (discovered.zclValues[i].cluster == cluster &&
          discovered.zclValues[i].attribute == attribute) slot = i;
    if (slot < 8) {
      discovered.zclValues[slot] = {cluster, attribute, datatype, raw};
      if (slot == discovered.zclValueCount) ++discovered.zclValueCount;
    }
  }
  const int index = findRecord(ieee, sourceEndpoint,
                               ZigbeeBridge::MeasurementType::Kpop);
  if (index >= 0 && records[index].profileId < profileCount) {
    const auto &profile = profiles[records[index].profileId];
    if (profile.kpopCluster && profile.kpopCluster == cluster &&
        profile.kpopAttribute == attribute)
      source = profile.kpop;
  }
  portEXIT_CRITICAL(&readingsLock);
  if (source.divisor) {
    if (cluster == 0x0400 && attribute == 0) {
      if (datatype == 0x21 && raw >= 0 && raw < 0xFFFF)
        queueMeasurement(raw == 0 ? 0 : std::pow(10.0, (raw - 1) / 10000.0),
                         false, sourceEndpoint, ieee, 0, cluster, attribute);
    } else {
      queueMeasurement(static_cast<double>(raw) / source.divisor, false,
                       sourceEndpoint, ieee, 0, cluster, attribute);
    }
  }
}

#ifdef SUPLA_ZIGBEE_GENERIC
void observeGenericCommand(const ZigbeeBridge::LastCommand &command,
                           bool allowButtonEvidence = true);
bool dispatchLearnedCommand(const ZigbeeBridge::LastCommand &command);
bool genericButtonDevice(const uint8_t ieee[8]);
#endif

void receiveStandardAttribute(const esp_zb_apsde_data_ind_t &frame,
                              uint16_t attribute, uint8_t datatype,
                              const uint8_t *value, uint8_t valueLength,
                              const uint8_t ieee[8]) {
  uint32_t bits = 0;
  for (uint8_t i = 0; i < valueLength; ++i)
    bits |= static_cast<uint32_t>(value[i]) << (i * 8);
  if (frame.cluster_id == 0x0006 || frame.cluster_id == 0x0008 || frame.cluster_id == 0x0300) {
    const int index = findRecord(ieee, frame.src_endpoint, ZigbeeBridge::MeasurementType::Lighting);
    if (index >= 0 && lights[index])
      SUPLA_LOG_DEBUG("Zigbee Light RX: t=%lu ms CH=%u NWK=0x%04X EP=%u cluster=0x%04X attribute=0x%04X seq=%u RX=%s value=0x%08lX",
                      static_cast<unsigned long>(millis()), records[index].channel,
                      frame.src_short_addr, frame.src_endpoint, frame.cluster_id, attribute,
                      frame.asdu[1], frame.asdu[2] == 0x0A ? "Report" : "Read response",
                      static_cast<unsigned long>(bits));
  }
  if (frame.cluster_id == 0x0300 && datatype == 0x21 && valueLength == 2) {
    const int index = findRecord(ieee, frame.src_endpoint, ZigbeeBridge::MeasurementType::Lighting);
    if (index >= 0 && lights[index]) lights[index]->attribute(attribute, bits);
  }
  const bool signedValue = datatype == 0x28 || datatype == 0x29 ||
                           datatype == 0x2B;
  if (signedValue && valueLength < 4 &&
      (bits & (1UL << (valueLength * 8 - 1))))
    bits |= 0xFFFFFFFFUL << (valueLength * 8);
  if (frame.cluster_id == 0x0006 && attribute == 0 && datatype == 0x10 &&
      valueLength == 1 && bits <= 1) {
    const int index = findRecord(ieee, frame.src_endpoint, ZigbeeBridge::MeasurementType::Relay);
    if (index >= 0 && relays[index]) {
      SUPLA_LOG_INFO("Zigbee Relay: t=%lu ms CH=%u NWK=0x%04X EP=%u RX=%s seq=%u OnOff=%u",
                     static_cast<unsigned long>(millis()), records[index].channel,
                     frame.src_short_addr, frame.src_endpoint,
                     frame.asdu[2] == 0x0A ? "Report" : "Read response", frame.asdu[1],
                     static_cast<unsigned>(bits));
      relays[index]->report(bits != 0, frame.asdu[2], frame.asdu[1]);
    }
    return;
  }
  ZigbeeCapabilities::Measurement measurement = {};
  if (signedValue || bits <= 0x7FFFFFFFUL)
    receiveKpopZcl(ieee, frame.src_endpoint, frame.cluster_id, attribute,
                   datatype, static_cast<int32_t>(bits));
  if (frame.cluster_id == 0x0406 && attribute == 0 &&
      (datatype == 0x18 || datatype == 0x20) && valueLength == 1) {
    queueMeasurement(bits & 1 ? 0 : 1, true, frame.src_endpoint, ieee,
                     0, frame.cluster_id, attribute);
    return;
  }
  if (frame.cluster_id == 0x0500 && attribute == 0x0002 && datatype == 0x19 &&
      valueLength == 2) {
    queueMeasurement(bits, true, frame.src_endpoint, ieee,
                     0, frame.cluster_id, attribute);
    return;
  }
  if (valueLength > 2 ||
      !ZigbeeCapabilities::normalize(frame.cluster_id, attribute, datatype,
                                     static_cast<uint16_t>(bits), &measurement)) {
    if (frame.cluster_id == 0x0001 && attribute == 0x0021)
      queueBattery(0xFF, frame.src_endpoint, ieee);
    return;
  }
  ZigbeeInterview::confirmCapability(ieee, frame.src_endpoint,
                                     measurement.capability);
  if (measurement.capability == ZigbeeCapabilities::Battery) {
    queueBattery(static_cast<uint8_t>(measurement.value), frame.src_endpoint,
                 ieee);
    return;
  }
  esp_zb_zcl_addr_t source = {};
  source.addr_type = ESP_ZB_ZCL_ADDR_TYPE_SHORT;
  source.u.short_addr = frame.src_short_addr;
  queueReading(measurement.value,
               measurement.capability == ZigbeeCapabilities::Temperature,
               frame.src_endpoint, source);
}

#ifdef SUPLA_ZIGBEE_GENERIC
void receiveButtonAttribute(const esp_zb_apsde_data_ind_t &frame, const uint8_t ieee[8],
                            uint16_t attribute, uint8_t datatype, uint32_t bits) {
  const bool multistateButton = frame.cluster_id == 0x0012 && attribute == 0x0055 &&
      (datatype == 0x21 || datatype == 0x23) &&
      bits != (datatype == 0x21 ? 0xFFFFUL : 0xFFFFFFFFUL);
  const bool onOffButton = frame.cluster_id == 0x0006 &&
      ((attribute == 0x0000 && datatype == 0x10 && bits == 1) ||
       (attribute == 0x8000 && (datatype == 0x20 || datatype == 0x21 || datatype == 0x23) &&
        bits >= 1 && bits <= 4));
  if ((multistateButton || onOffButton) && genericButtonDevice(ieee)) {
    ZigbeeBridge::LastCommand event = {};
    memcpy(event.ieee, ieee, 8);
    event.nwk = frame.src_short_addr;
    event.endpoint = frame.src_endpoint;
    event.cluster = frame.cluster_id;
    event.command = 0xFE;
    event.payloadLength = event.capturedLength = 7;
    event.payload[0] = attribute;
    event.payload[1] = attribute >> 8;
    event.payload[2] = datatype;
    for (uint8_t i = 0; i < 4; ++i) event.payload[3 + i] = bits >> (8 * i);
    if (frame.asdu[0] & 0x04) {
      event.payload[7] = frame.asdu[1];
      event.payload[8] = frame.asdu[2];
      event.payloadLength = event.capturedLength = 9;
    }
    observeGenericCommand(event);
    dispatchLearnedCommand(event);
  }
}

void receiveGenericAttributes(const esp_zb_apsde_data_ind_t &frame,
                              const uint8_t ieee[8]) {
  const uint8_t *data = frame.asdu;
  const bool manufacturerSpecific = data[0] & 0x04;
  uint16_t offset = manufacturerSpecific ? 5 : 3;
  if (frame.asdu_length < offset) return;
  const uint8_t command = data[offset - 1];
  const bool buttonReport = command == 0x0A &&
      (frame.cluster_id == 0x0006 || frame.cluster_id == 0x0012);
  if ((data[0] & 0x0C) && !buttonReport) return;
  for (; offset < frame.asdu_length;) {
    if (frame.asdu_length - offset < 2) return;
    const uint16_t attribute = data[offset] |
                              (static_cast<uint16_t>(data[offset + 1]) << 8);
    offset += 2;
    if (command == 0x01) {
      if (frame.asdu_length - offset < 1) return;
      if (data[offset++] != 0) continue;
    }
    if (frame.asdu_length - offset < 1) return;
    const uint8_t datatype = data[offset++];
    const uint16_t remaining = frame.asdu_length - offset;
    uint16_t prefix = 0;
    switch (datatype) {
      case ESP_ZB_ZCL_ATTR_TYPE_OCTET_STRING:
      case ESP_ZB_ZCL_ATTR_TYPE_CHAR_STRING:
        if (remaining < 1 || data[offset] == 0xFF) return;
        prefix = data[offset];
        break;
      case ESP_ZB_ZCL_ATTR_TYPE_LONG_OCTET_STRING:
      case ESP_ZB_ZCL_ATTR_TYPE_LONG_CHAR_STRING:
        if (remaining < 2) return;
        prefix = data[offset] | (static_cast<uint16_t>(data[offset + 1]) << 8);
        if (prefix == 0xFFFF) return;
        break;
      case ESP_ZB_ZCL_ATTR_TYPE_ARRAY:
      case ESP_ZB_ZCL_ATTR_TYPE_16BIT_ARRAY:
      case ESP_ZB_ZCL_ATTR_TYPE_32BIT_ARRAY:
      case ESP_ZB_ZCL_ATTR_TYPE_STRUCTURE:
      case ESP_ZB_ZCL_ATTR_TYPE_SET:
      case ESP_ZB_ZCL_ATTR_TYPE_BAG:
        return;
    }
    const uint16_t size = esp_zb_zcl_get_attribute_size(
        datatype, reinterpret_cast<uint8_t *>(&prefix));
    if (size == 0xFFFF || size > remaining) return;
    if ((frame.cluster_id == 0x0006 && attribute == 0x0000 && datatype == 0x10) ||
        datatype == 0x18 || datatype == 0x20 || datatype == 0x28 ||
        datatype == 0x21 || datatype == 0x29 ||
        datatype == 0x23 || datatype == 0x2B) {
      if (!size || size > sizeof(uint32_t)) return;
      if (buttonReport) {
        uint32_t bits = 0;
        for (uint16_t i = 0; i < size; ++i)
          bits |= static_cast<uint32_t>(data[offset + i]) << (8 * i);
        receiveButtonAttribute(frame, ieee, attribute, datatype, bits);
      }
      if (!manufacturerSpecific)
        receiveStandardAttribute(frame, attribute, datatype, data + offset,
                                 static_cast<uint8_t>(size), ieee);
    }
    offset += size;
  }
}
#endif

void receiveStandardZcl(const esp_zb_apsde_data_ind_t &frame) {
  if (frame.status != 0 || frame.profile_id != ESP_ZB_AF_HA_PROFILE_ID ||
      !frame.src_endpoint || !frame.asdu || frame.asdu_length < 3)
    return;
  const uint8_t *data = frame.asdu;
#ifdef SUPLA_ZIGBEE_GENERIC
  if ((data[0] & 0x07) == 0x04 &&
      (frame.cluster_id == 0x0006 || frame.cluster_id == 0x0012) &&
      frame.asdu_length >= 5 && data[4] == 0x0A) {
    uint8_t ieee[8] = {};
    if (esp_zb_ieee_address_by_short(frame.src_short_addr, ieee) == ESP_OK)
      receiveGenericAttributes(frame, ieee);
    return;
  }
#endif
  if (frame.cluster_id == kCoolkitTamperCluster && (data[0] & 0x03) == 0) {
    uint8_t ieee[8] = {};
    if (esp_zb_ieee_address_by_short(frame.src_short_addr, ieee) == ESP_OK) {
      const bool manufacturerSpecific = data[0] & 0x04;
      const uint8_t headerSize = manufacturerSpecific ? 5 : 3;
      if (frame.asdu_length < headerSize ||
          (manufacturerSpecific && (data[1] | data[2] << 8) != kCoolkitManufacturer)) return;
      const uint8_t command = data[headerSize - 1];
      auto handleUnsupportedRead = [&](uint8_t status) {
        if (status != 0x82 && status != 0x84 && status != 0x86 && status != 0xC3)
          return;
        portENTER_CRITICAL(&readingsLock);
        const int index = findRecord(ieee, frame.src_endpoint,
                                     ZigbeeBridge::MeasurementType::IasTamper);
        if (index >= 0 && binaryInitialReads[index].attempts &&
            binaryInitialReads[index].sequence == data[headerSize - 2])
          binaryInitialReads[index].coolkitUnsupported = true;
        portEXIT_CRITICAL(&readingsLock);
      };
      if (command == 0x0B && frame.asdu_length >= headerSize + 2) {
        if (data[headerSize] == 0x00) handleUnsupportedRead(data[headerSize + 1]);
        return;
      }
      if (command != 0x0A && command != 0x01) return;
      for (uint16_t offset = headerSize; offset + 2 <= frame.asdu_length;) {
        const uint16_t attribute = data[offset] | data[offset + 1] << 8;
        offset += 2;
        if (command == 0x01) {
          if (offset >= frame.asdu_length) break;
          const uint8_t status = data[offset++];
          if (status) {
            if (attribute == kCoolkitTamperAttribute) handleUnsupportedRead(status);
            continue;
          }
        }
        if (offset >= frame.asdu_length) break;
        const uint8_t datatype = data[offset++];
        if (datatype != 0x20 || offset >= frame.asdu_length) break;
        const uint8_t value = data[offset++];
        if (attribute == kCoolkitTamperAttribute && value <= 1)
          queueMeasurement(value, true, frame.src_endpoint, ieee, 0, frame.cluster_id, attribute);
      }
      return;
    }
  }
  if ((data[0] & 0x07) != 0) return;
  const uint8_t command = data[2];
  if (command != 0x0A && command != 0x01) return;
  uint8_t ieee[8] = {};
  if (esp_zb_ieee_address_by_short(frame.src_short_addr, ieee) != ESP_OK) return;
  portENTER_CRITICAL(&readingsLock);
  bool capture = frame.src_endpoint == meteringEndpoint && memcmp(ieee, meteringIeee, 8) == 0;
  bool requestedCluster = false;
  for (uint8_t i = 0; i < meteringDiagnosticCount; ++i)
    requestedCluster |= meteringDiagnostics[i].cluster == frame.cluster_id;
  capture &= requestedCluster;
  portEXIT_CRITICAL(&readingsLock);
  const int meter = findRecord(ieee, frame.src_endpoint, ZigbeeBridge::MeasurementType::ElectricityMeter);
  bool lighting = false;
  lighting = frame.cluster_id == 0x0300 && findRecord(ieee, frame.src_endpoint, ZigbeeBridge::MeasurementType::Lighting) >= 0;
  if (capture || lighting || (meter >= 0 && (frame.cluster_id == 0x0B04 || frame.cluster_id == 0x0702))) {
    uint16_t offset = 3;
    for (; offset < frame.asdu_length;) {
      if (frame.asdu_length - offset < 2) return;
      const uint16_t attribute = data[offset] | (static_cast<uint16_t>(data[offset + 1]) << 8);
      offset += 2;
      uint8_t status = 0, datatype = 0;
      uint64_t raw = 0;
      const uint8_t *bytes = nullptr;
      uint16_t length = 0;
      if (command == 0x01) {
        if (frame.asdu_length - offset < 1) return;
        status = data[offset++];
      }
      if (!status) {
        if (frame.asdu_length - offset < 1) return;
        datatype = data[offset++];
        uint16_t prefix = 0;
        if (datatype == 0x41 || datatype == 0x42) {
          if (frame.asdu_length - offset < 1 || data[offset] == 0xFF) return;
          prefix = data[offset];
        } else if (datatype == 0x43 || datatype == 0x44) {
          if (frame.asdu_length - offset < 2) return;
          prefix = data[offset] | (static_cast<uint16_t>(data[offset + 1]) << 8);
          if (prefix == 0xFFFF) return;
        } else if (datatype != 0x10 && (datatype < 0x18 || datatype > 0x31) &&
                   (datatype < 0x38 || datatype > 0x3A)) return;
        const uint16_t size = esp_zb_zcl_get_attribute_size(datatype, reinterpret_cast<uint8_t *>(&prefix));
        if (!size || size > frame.asdu_length - offset) return;
        bytes = data + offset;
        length = size;
        for (uint8_t i = 0; i < size && i < sizeof(raw); ++i) raw |= static_cast<uint64_t>(data[offset + i]) << (8 * i);
        offset += size;
      }
      portENTER_CRITICAL(&readingsLock);
      int diagnostic = -1;
      if (frame.src_endpoint == meteringEndpoint && memcmp(ieee, meteringIeee, 8) == 0)
        for (uint8_t i = 0; i < meteringDiagnosticCount; ++i)
          if (meteringDiagnostics[i].cluster == frame.cluster_id &&
              meteringDiagnostics[i].attribute == attribute) { diagnostic = i; break; }
      bool fresh = acceptMeterRead(ieee, frame.src_endpoint, frame.cluster_id,
                                   attribute, data[1], command == 0x0A);
      bool late = false;
      if (diagnostic >= 0) {
        const uint16_t bit = 1U << diagnostic;
        const uint8_t step = frame.cluster_id == meteringDiagnostics[0].cluster ? 0 : 1;
        if (command == 0x01) {
          late = fresh && (data[1] != meteringSequences[step] || !(meteringPending & bit));
        }
        if (fresh && (command == 0x0A || data[1] == meteringSequences[step])) {
          meteringPending &= ~bit;
          meteringReadEligible &= ~bit;
        }
      }
      if (meter >= 0 && fresh && !status) {
        auto &reading = meterReadings[meter];
        int field = -1;
        if (frame.cluster_id == 0x0B04 && datatype == 0x21) {
          if (attribute == 0x0505) field = 0;
          if (attribute == 0x0508) field = 1;
        }
        if (frame.cluster_id == 0x0B04 && attribute == 0x050B && datatype == 0x29 && raw != 0x8000) field = 2;
        if (frame.cluster_id == 0x0702 && attribute == 0 && datatype == 0x25 && raw != 0xFFFFFFFFFFFFULL) field = 3;
        if (field >= 0 && !(field < 2 && raw == 0xFFFF)) {
          reading.raw[field] = raw;
          reading.received |= 1 << field;
          reading.pending = true;
        }
        if (frame.cluster_id == 0x0B04 && attribute >= 0x0600 && attribute <= 0x0605 && datatype == 0x21 && raw && raw != 0xFFFF) {
          const uint8_t index = (attribute - 0x0600) / 2;
          if (attribute & 1) reading.divisor[index] = raw;
          else reading.multiplier[index] = raw;
          reading.pending = true;
        }
        if (frame.cluster_id == 0x0702 && (attribute == 0x0301 || attribute == 0x0302) && datatype == 0x22 && raw && raw != 0xFFFFFF) {
          if (attribute == 0x0301) reading.multiplier[3] = raw;
          else reading.divisor[3] = raw;
          reading.pending = true;
        }
        if (frame.cluster_id == 0x0702 && attribute == 0x0300 && datatype == 0x30)
          reading.energyKwh = raw == 0;
      }
      if (diagnostic >= 0 && fresh && (command == 0x0A ||
          data[1] == meteringSequences[frame.cluster_id == meteringDiagnostics[0].cluster ? 0 : 1])) {
        auto &value = meteringDiagnostics[diagnostic];
        value.raw = raw;
        value.length = length;
        if (bytes) memcpy(value.bytes, bytes, length < sizeof(value.bytes) ? length : sizeof(value.bytes));
        value.datatype = datatype;
        value.status = status;
      }
      portEXIT_CRITICAL(&readingsLock);
      if (diagnostic >= 0 || (meter >= 0 && (frame.cluster_id == 0x0B04 || frame.cluster_id == 0x0702)))
        SUPLA_LOG_DEBUG("Zigbee Meter: t=%lu ms IEEE=%02X%02X%02X%02X%02X%02X%02X%02X EP=%u cluster=0x%04X attribute=0x%04X seq=%u RX=%s type=0x%02X raw=0x%llX status=0x%02X %s",
                        static_cast<unsigned long>(millis()), ieee[7], ieee[6], ieee[5], ieee[4],
                        ieee[3], ieee[2], ieee[1], ieee[0], frame.src_endpoint, frame.cluster_id,
                        attribute, data[1], command == 0x0A ? "Report" : "Read response", datatype,
                        static_cast<unsigned long long>(raw), status, fresh ? (late ? "accepted late Read" : "accepted") : "ignored stale Read");
      if (lighting && !status && datatype == 0x21 && length == 2)
        receiveStandardAttribute(frame, attribute, datatype, bytes, length, ieee);
    }
  }
#ifdef SUPLA_ZIGBEE_GENERIC
  if (frame.cluster_id != ZigbeeTuya::kCluster
      && findRecord(ieee, frame.src_endpoint, ZigbeeBridge::MeasurementType::Relay) < 0
      ) {
    const int stored = findRecord(ieee, frame.src_endpoint);
    ZigbeeInterview::Info interview = {};
    if (ZigbeeInterview::get(ieee, &interview) &&
        (stored < 0 || records[stored].profileId == kStandardProfile) &&
        !ZigbeeDefinitions::find(interview) &&
        !ZigbeeDefinitions::suggestedMapping(interview.manufacturer, interview.model) &&
        findStoredProfile(interview.manufacturer, interview.model) < 0) {
      receiveGenericAttributes(frame, ieee);
      return;
    }
  }
#endif
  if (frame.asdu_length < 7) return;
  uint16_t offset = 3;
  if (frame.asdu_length < offset + (command == 0x01 ? 5 : 4)) return;
  const uint16_t attribute = data[offset] |
                             (static_cast<uint16_t>(data[offset + 1]) << 8);
  offset += 2;
  if (command == 0x01 && data[offset++] != 0) return;
  const uint8_t datatype = data[offset++];
  const uint8_t valueLength = (
                               datatype == 0x10 ||
                               datatype == 0x18 || datatype == 0x20 ||
                               datatype == 0x28) ? 1 :
                              (datatype == 0x21 || datatype == 0x29) ? 2 :
                              (datatype == 0x23 || datatype == 0x2B) ? 4 : 0;
  if (!valueLength || frame.asdu_length < offset + valueLength) return;
  receiveStandardAttribute(frame, attribute, datatype, data + offset,
                           valueLength, ieee);
}

void receiveTemperature(float value, uint8_t sourceEndpoint, esp_zb_zcl_addr_t source) {
  if (!std::isfinite(value) || value < -100 || value > 100) return;
  uint8_t ieee[8] = {};
  if (source.addr_type == ESP_ZB_ZCL_ADDR_TYPE_SHORT &&
      esp_zb_ieee_address_by_short(source.u.short_addr, ieee) == ESP_OK)
    ZigbeeInterview::confirmCapability(ieee, sourceEndpoint,
                                       ZigbeeCapabilities::Temperature);
  else if (source.addr_type == ESP_ZB_ZCL_ADDR_TYPE_IEEE)
    ZigbeeInterview::confirmCapability(source.u.ieee_addr, sourceEndpoint,
                                       ZigbeeCapabilities::Temperature);
  queueReading(value, true, sourceEndpoint, source);
}

void receiveHumidity(float value, uint8_t sourceEndpoint, esp_zb_zcl_addr_t source) {
  if (!std::isfinite(value) || value < 0 || value > 100) return;
  uint8_t ieee[8] = {};
  if (source.addr_type == ESP_ZB_ZCL_ADDR_TYPE_SHORT &&
      esp_zb_ieee_address_by_short(source.u.short_addr, ieee) == ESP_OK)
    ZigbeeInterview::confirmCapability(ieee, sourceEndpoint,
                                       ZigbeeCapabilities::Humidity);
  else if (source.addr_type == ESP_ZB_ZCL_ADDR_TYPE_IEEE)
    ZigbeeInterview::confirmCapability(source.u.ieee_addr, sourceEndpoint,
                                       ZigbeeCapabilities::Humidity);
  queueReading(value, false, sourceEndpoint, source);
}

bool dispatchLearnedCommand(const ZigbeeBridge::LastCommand &command) {
      bool matched = false;
      for (uint8_t recordIndex = 0; recordIndex < recordCount; ++recordIndex) {
        if (records[recordIndex].endpoint != command.endpoint ||
            records[recordIndex].measurementType !=
                ZigbeeBridge::MeasurementType::ActionTrigger ||
            records[recordIndex].profileId != kStandardProfile ||
            memcmp(records[recordIndex].ieee, command.ieee,
                   sizeof(command.ieee)) != 0)
          continue;
        for (uint8_t action = 0; action < 3; ++action) {
          const auto &signature = buttonSignatures[recordIndex][action];
          if (!signature.enabled || signature.cluster != command.cluster ||
              signature.endpoint != command.endpoint ||
              signature.command != command.command ||
              signature.length != command.payloadLength ||
              memcmp(signature.payload, command.payload, signature.length) != 0)
            continue;
          ZigbeeEvent event = {};
          memcpy(event.ieee, command.ieee, sizeof(event.ieee));
          event.endpoint = command.endpoint;
          event.button = {true, 1};
          event.recordIndex = recordIndex;
          event.event = static_cast<LocalEvent>(action);
          queueZigbeeEvent(event);
          matched = true;
          break;
        }
      }
  return matched;
}

#ifdef SUPLA_ZIGBEE_GENERIC
ZigbeeBridge::ObservedEvent observedEvents[ZigbeeBridge::kObservedEvents] = {};
uint32_t observationSerial = 0;
ZigbeeBridge::LastCommand buttonEvidence[4] = {};
struct ButtonLearningSession {
  uint8_t ieee[8];
  uint8_t action;
  uint8_t endpoint;
  bool active;
  bool confirmed;
  uint32_t started;
  uint32_t selected;
} buttonLearning = {};

bool genericButtonDevice(const uint8_t ieee[8]) {
  ZigbeeInterview::Info interview = {};
  return ZigbeeInterview::get(ieee, &interview) &&
         !ZigbeeDefinitions::suggestedMapping(interview.manufacturer, interview.model) &&
         findStoredProfile(interview.manufacturer, interview.model) < 0;
}

void observeGenericCommand(const ZigbeeBridge::LastCommand &command,
                           bool allowButtonEvidence) {
  if (!command.endpoint || command.capturedLength > sizeof(command.payload) ||
      command.payloadLength != command.capturedLength ||
      !genericButtonDevice(command.ieee)) return;
  portENTER_CRITICAL(&readingsLock);
  const bool buttonLike =
      (command.cluster == 0x0006 && (command.command <= 2 || command.command >= 0x80)) ||
      (command.cluster == 0x0008 && command.command <= 9) ||
      (command.cluster == 0x0005 && command.command == 0x05) ||
      (command.cluster == 0x0012 && command.command == 0xFE) ||
      (command.cluster == 0xEF00 && command.command == 0xFF && command.capturedLength == 6 &&
       (command.payload[1] == 0x01 || command.payload[1] == 0x04));
  if (allowButtonEvidence && buttonLike && ((discoveryPresent && memcmp(discovered.ieee, command.ieee, 8) == 0) ||
                    (buttonLearning.active && memcmp(buttonLearning.ieee, command.ieee, 8) == 0))) {
    uint8_t evidenceSlot = 0;
    for (uint8_t i = 0; i < 4; ++i) {
      if (buttonEvidence[i].endpoint == command.endpoint &&
          memcmp(buttonEvidence[i].ieee, command.ieee, 8) == 0) {
        evidenceSlot = i;
        break;
      }
      if (!buttonEvidence[i].endpoint ||
          memcmp(buttonEvidence[i].ieee, command.ieee, 8) != 0) evidenceSlot = i;
    }
    buttonEvidence[evidenceSlot] = command;
  }
  if (!buttonLearning.active || buttonLearning.confirmed ||
      static_cast<uint32_t>(millis() - buttonLearning.started) >= 30000 ||
      memcmp(buttonLearning.ieee, command.ieee, 8) != 0 ||
      (buttonLearning.endpoint && buttonLearning.endpoint != command.endpoint)) {
    portEXIT_CRITICAL(&readingsLock);
    return;
  }
  uint8_t slot = 0;
  bool found = false;
  for (uint8_t i = 0; i < ZigbeeBridge::kObservedEvents; ++i) {
    const auto &other = observedEvents[i].fingerprint;
    if (observedEvents[i].count && other.endpoint == command.endpoint &&
        other.cluster == command.cluster && other.command == command.command &&
        other.payloadLength == command.payloadLength &&
        memcmp(other.ieee, command.ieee, 8) == 0 &&
        memcmp(other.payload, command.payload, command.capturedLength) == 0) {
      slot = i;
      found = true;
      break;
    }
    if (other.serial != buttonLearning.selected &&
        (observedEvents[slot].fingerprint.serial == buttonLearning.selected ||
         other.serial < observedEvents[slot].fingerprint.serial)) slot = i;
  }
  auto &event = observedEvents[slot];
  const uint32_t evicted = !found && event.count ? event.fingerprint.serial : 0;
  if (!found) event = {};
  const uint32_t identity = found ? event.fingerprint.serial : ++observationSerial;
  event.fingerprint = command;
  event.fingerprint.serial = identity;
  if (event.count < 0xFFFF) ++event.count;
  event.lastReceived = millis();
  event.action = ZigbeeBridge::GenericAction::Unknown;
  for (uint8_t i = 0; i < recordCount; ++i) {
    if (records[i].measurementType != ZigbeeBridge::MeasurementType::ActionTrigger ||
        records[i].profileId != kStandardProfile || records[i].endpoint != command.endpoint ||
        memcmp(records[i].ieee, command.ieee, 8) != 0) continue;
    for (uint8_t action = 0; action < 3; ++action) {
      const auto &signature = buttonSignatures[i][action];
      if (signature.enabled && signature.cluster == command.cluster &&
          signature.command == command.command && signature.length == command.payloadLength &&
          memcmp(signature.payload, command.payload, signature.length) == 0)
        event.action = static_cast<ZigbeeBridge::GenericAction>(action);
    }
  }
  const uint16_t occurrences = event.count;
  uint8_t candidates = 0;
  for (const auto &candidate : observedEvents) candidates += candidate.count != 0;
  if (candidates == 1) buttonLearning.selected = identity;
  portEXIT_CRITICAL(&readingsLock);
  if (evicted) SUPLA_LOG_DEBUG("Learning candidate evicted: Fingerprint=%lu", static_cast<unsigned long>(evicted));
  char payload[49] = {};
  for (uint8_t i = 0; i < command.capturedLength; ++i)
    snprintf(payload + i * 2, 3, "%02X", command.payload[i]);
  SUPLA_LOG_DEBUG("Candidate observed: EP=%u Cluster=0x%04X Command=0x%02X Payload=%s Fingerprint=%lu OccurrencesSinceLearn=%u",
                  command.endpoint, command.cluster, command.command, payload,
                  static_cast<unsigned long>(identity), occurrences);
}
#endif

bool receiveTuya(esp_zb_apsde_data_ind_t frame) {
  if (frame.status != 0 || frame.cluster_id != ZigbeeTuya::kCluster ||
      frame.profile_id != ESP_ZB_AF_HA_PROFILE_ID || frame.dst_endpoint != 1 ||
      frame.src_endpoint == 0 || !frame.asdu)
    return false;
  if (ZigbeeTuya::gatewayStatusRequested(frame.asdu, frame.asdu_length)) {
    const uint8_t sequence = frame.asdu[(frame.asdu[0] & 0x04) ? 3 : 1];
    portENTER_CRITICAL(&readingsLock);
    tuyaGatewayStatusAddress = frame.src_short_addr;
    tuyaGatewayStatusEndpoint = frame.src_endpoint;
    tuyaGatewayStatusSequence = sequence;
    tuyaGatewayStatusPending = true;
    portEXIT_CRITICAL(&readingsLock);
    return true;
  }
  if (frame.asdu_length < 9) return false;
  uint16_t offset = 0;
  if (!ZigbeeTuya::begin(frame.asdu, frame.asdu_length, &offset)) return false;
  uint8_t ieee[8] = {};
  if (esp_zb_ieee_address_by_short(frame.src_short_addr, ieee) != ESP_OK)
    return false;
  ZigbeeInterview::retryOnReport(ieee);
  ZigbeeInterview::Info interview = {};
  ZigbeeInterview::get(ieee, &interview);
  const auto *definition = ZigbeeDefinitions::find(interview);
  ZigbeeTuya::Report report = {};
  while (ZigbeeTuya::next(frame.asdu, frame.asdu_length, &offset, &report)) {
      const uint8_t dp = report.dp;
      const uint8_t type = report.datatype;
      const int32_t value = report.value;
#ifdef SUPLA_ZIGBEE_GENERIC
      if ((type == 0x01 || type == 0x04) && genericButtonDevice(ieee)) {
        ZigbeeBridge::LastCommand event = {};
        memcpy(event.ieee, ieee, 8);
        event.nwk = frame.src_short_addr;
        event.endpoint = frame.src_endpoint;
        event.cluster = ZigbeeTuya::kCluster;
        event.command = 0xFF;
        event.payloadLength = event.capturedLength = 6;
        event.payload[0] = dp;
        event.payload[1] = type;
        for (uint8_t i = 0; i < 4; ++i)
          event.payload[2 + i] = static_cast<uint32_t>(value) >> (8 * i);
        observeGenericCommand(event, false);
        dispatchLearnedCommand(event);
      }
#endif
      uint8_t profileId = kStandardProfile;
      ZigbeeBridge::Source temperature = {};
      ZigbeeBridge::Source humidity = {};
      uint8_t batteryDp = 0;
      uint8_t binaryDp = 0;
      ZigbeeBridge::Source kpop = {};
      portENTER_CRITICAL(&readingsLock);
      if (!discoveryPresent) {
        memcpy(discovered.ieee, ieee, sizeof(ieee));
        discovered.endpoint = frame.src_endpoint;
        discoveryPresent = true;
      }
      if (discoveryPresent && discovered.endpoint == frame.src_endpoint &&
          memcmp(discovered.ieee, ieee, sizeof(ieee)) == 0) {
        uint8_t slot = discovered.valueCount;
        for (uint8_t i = 0; i < discovered.valueCount; ++i)
          if (discovered.values[i].dp == dp) slot = i;
        if (slot < 12) {
          discovered.values[slot] = {dp, type, value};
          if (slot == discovered.valueCount) ++discovered.valueCount;
        }
      }
      const int storedProfile = findStoredProfile(interview.manufacturer,
                                                  interview.model);
      if (storedProfile >= 0) profileId = storedProfile;
      else if (definition) profileId = ZigbeeDefinitions::profileId(*definition);
      for (uint8_t i = 0; i < recordCount; ++i)
        if (records[i].endpoint == frame.src_endpoint &&
            memcmp(records[i].ieee, ieee, sizeof(ieee)) == 0)
          profileId = records[i].profileId;
      if (profileId < profileCount) {
        const auto &profile = profiles[profileId];
        temperature = profile.temperature;
        humidity = profile.humidity;
        batteryDp = profile.batteryDp;
        binaryDp = profile.binaryDp;
        kpop = profile.kpop;
      } else if (const auto *selected = ZigbeeDefinitions::byProfileId(profileId)) {
        temperature = selected->temperature;
        humidity = selected->humidity;
        batteryDp = selected->batteryDp;
        binaryDp = selected->binaryDp;
        kpop = selected->kpop;
      }
      portEXIT_CRITICAL(&readingsLock);
      if (profileId != kStandardProfile) {
        esp_zb_zcl_addr_t source = {};
        source.addr_type = ESP_ZB_ZCL_ADDR_TYPE_SHORT;
        source.u.short_addr = frame.src_short_addr;
        if (dp == temperature.dp && temperature.divisor)
          queueReading(static_cast<float>(value) / temperature.divisor, true,
                       frame.src_endpoint, source, dp);
        if (dp == humidity.dp && humidity.divisor)
          queueReading(static_cast<float>(value) / humidity.divisor, false,
                       frame.src_endpoint, source, dp);
        if (dp == batteryDp && type == 0x02 && value >= 0 && value <= 100)
          queueBattery(static_cast<uint8_t>(value), frame.src_endpoint, ieee);
        if (binaryDp && binaryDp != 0xFF && binaryDp != kIasZoneSource &&
            dp == binaryDp &&
            type == 0x04 && value >= 0 && value <= 1)
          queueMeasurement(value, true, frame.src_endpoint, ieee, dp);
        if (kpop.dp && dp == kpop.dp && type == 0x02 && kpop.divisor)
          queueMeasurement(static_cast<double>(value) / kpop.divisor,
                           false, frame.src_endpoint, ieee, dp);
      }
  }
  return true;
}

void receiveIasZoneStatus(const uint8_t ieee[8], uint8_t endpoint,
                          uint16_t status) {
  receiveKpopZcl(ieee, endpoint, 0x0500, 0x0002, 0x19, status);
}

bool sendZclLocked(uint16_t shortAddress, uint8_t endpoint, uint16_t cluster,
                   uint8_t *frame, uint8_t length) {
  esp_zb_apsde_data_req_t request = {};
  request.dst_addr_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT;
  request.dst_addr.addr_short = shortAddress;
  request.dst_endpoint = endpoint;
  request.src_endpoint = 1;
  request.profile_id = ESP_ZB_AF_HA_PROFILE_ID;
  request.cluster_id = cluster;
  request.asdu = frame;
  request.asdu_length = length;
  request.tx_options = ESP_ZB_APSDE_TX_OPT_ACK_TX;
  return esp_zb_aps_data_request(&request) == ESP_OK;
}

void requestBattery(const ZigbeeInterview::Info &interview) {
  for (uint8_t i = 0; i < interview.capabilityCount; ++i) {
    const auto &capability = interview.capabilities[i];
    if (!(capability.candidates & ZigbeeCapabilities::Battery)) continue;
    if (!esp_zb_lock_acquire(0)) return;
    static uint8_t sequence = 0;
    uint8_t request[] = {0x10, ++sequence, 0x00, 0x21, 0x00};
    sendZclLocked(interview.nwk, capability.endpoint, 0x0001, request, sizeof(request));
    esp_zb_lock_release();
    return;
  }
}

bool sendIasEnrollLocked(uint16_t shortAddress, uint8_t endpoint,
                         uint8_t sequence) {
  if (shortAddress == 0xFFFF || !endpoint) return false;
  bool cieWritten = false;
  for (uint8_t i = 0; i < iasCieWrittenCount; ++i)
    cieWritten |= iasCieWritten[i] == shortAddress;
  if (!cieWritten) {
    uint8_t writeCie[14] = {0x00, static_cast<uint8_t>(sequence ^ 0x80), 0x02,
                            0x10, 0x00, 0xF0};
    esp_zb_get_long_address(writeCie + 6);
    if (!sendZclLocked(shortAddress, endpoint, 0x0500, writeCie,
                       sizeof(writeCie)))
      return false;
    iasCieWritten[iasCieWrittenCount % 8] = shortAddress;
    if (iasCieWrittenCount < 8) ++iasCieWrittenCount;
  }
  uint8_t enrollResponse[] = {0x01, sequence, 0x00, 0x00, 0x00};
  uint8_t readState[] = {0x00, static_cast<uint8_t>(sequence ^ 0x40), 0x00,
                         0x00, 0x00, 0x10, 0x00};
  return sendZclLocked(shortAddress, endpoint, 0x0500, enrollResponse,
                       sizeof(enrollResponse)) &&
         sendZclLocked(shortAddress, endpoint, 0x0500, readState,
                       sizeof(readState));
}

void apsConfirmHandler(esp_zb_apsde_data_confirm_t confirm) {
  if (confirm.dst_addr_mode != ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT || confirm.src_endpoint != 1) return;
  if (confirm.status != 0) {
    uint8_t ieee[8] = {};
    if (esp_zb_ieee_address_by_short(confirm.dst_addr.addr_short, ieee) == ESP_OK)
      ZigbeeInterview::onTransmissionFailure(ieee);
  }
  const uint8_t headerSize = confirm.asdu && confirm.asdu_length && (confirm.asdu[0] & 0x04) ? 5 : 3;
  const bool hasHeader = confirm.asdu && confirm.asdu_length >= headerSize;
  if (hasHeader && confirm.asdu_length == headerSize + 2 &&
      confirm.asdu[headerSize - 1] == 0x00 &&
      ((confirm.asdu[0] == 0x00 && confirm.asdu[3] == 0x02 && confirm.asdu[4] == 0x00) ||
       (confirm.asdu[0] == 0x04 && confirm.asdu[1] == (kCoolkitManufacturer & 0xFF) &&
        confirm.asdu[2] == (kCoolkitManufacturer >> 8) &&
        confirm.asdu[5] == (kCoolkitTamperAttribute & 0xFF) &&
        confirm.asdu[6] == (kCoolkitTamperAttribute >> 8)))) {
    uint8_t ieee[8] = {};
    if (esp_zb_ieee_address_by_short(confirm.dst_addr.addr_short, ieee) == ESP_OK) {
      portENTER_CRITICAL(&readingsLock);
      for (uint8_t i = 0; i < recordCount; ++i) {
        auto &read = binaryInitialReads[i];
        if (binarySensors[i] && read.apsPending && read.sequence == confirm.asdu[headerSize - 2] &&
            records[i].endpoint == confirm.dst_endpoint && memcmp(records[i].ieee, ieee, 8) == 0) {
          read.apsPending = false;
        }
      }
      portEXIT_CRITICAL(&readingsLock);
    }
  }
  if (hasHeader && headerSize == 3 && confirm.asdu_length == 3 &&
      confirm.asdu[0] == 0x01 && confirm.asdu[2] <= 1) {
    uint8_t ieee[8] = {};
    if (esp_zb_ieee_address_by_short(confirm.dst_addr.addr_short, ieee) == ESP_OK) {
      const int relay = findRecord(ieee, confirm.dst_endpoint, ZigbeeBridge::MeasurementType::Relay);
      if (relay >= 0 && relays[relay])
        relays[relay]->transmissionComplete(confirm.asdu[1], confirm.asdu[2], confirm.status);
    }
  }
  SUPLA_LOG_INFO("Zigbee APS confirmation: t=%lu ms NWK=0x%04X EP=%u seq=%d cmd=%d length=%lu status=0x%02X",
                 static_cast<unsigned long>(millis()), confirm.dst_addr.addr_short,
                 confirm.dst_endpoint, hasHeader ? confirm.asdu[headerSize - 2] : -1,
                 hasHeader ? confirm.asdu[headerSize - 1] : -1,
                 static_cast<unsigned long>(confirm.asdu_length), confirm.status);
}

bool apsHandler(esp_zb_apsde_data_ind_t frame) {
  if (frame.status == 0 && frame.profile_id == ESP_ZB_AF_HA_PROFILE_ID &&
      frame.asdu && frame.asdu_length >= 5 && (frame.asdu[0] & 0x07) == 0 && frame.asdu[2] == 0x0B) {
    SUPLA_LOG_DEBUG("Zigbee ZCL default response: t=%lu ms NWK=0x%04X EP=%u cluster=0x%04X seq=%u cmd=0x%02X status=0x%02X",
                    static_cast<unsigned long>(millis()), frame.src_short_addr, frame.src_endpoint,
                    frame.cluster_id, frame.asdu[1], frame.asdu[3], frame.asdu[4]);
    if (frame.cluster_id == 0x0006 && frame.dst_endpoint == 1 && (frame.asdu[0] & 0x08)) {
      uint8_t ieee[8] = {};
      if (esp_zb_ieee_address_by_short(frame.src_short_addr, ieee) == ESP_OK) {
        const int relay = findRecord(ieee, frame.src_endpoint, ZigbeeBridge::MeasurementType::Relay);
        if (relay >= 0 && relays[relay])
          relays[relay]->confirm(frame.asdu[1], frame.asdu[3], frame.asdu[4]);
      }
    }
  }
  if (frame.cluster_id == ZigbeeTuya::kCluster && frame.asdu) {
    uint8_t ieee[8] = {};
    if (esp_zb_ieee_address_by_short(frame.src_short_addr, ieee) == ESP_OK) {
      decltype(discovered.tuyaDiagnostic) diagnostic = {};
      diagnostic.length = frame.asdu_length;
      diagnostic.capturedLength = frame.asdu_length > sizeof(diagnostic.frame)
                                      ? sizeof(diagnostic.frame) : frame.asdu_length;
      memcpy(diagnostic.frame, frame.asdu, diagnostic.capturedLength);
      diagnostic.sourceEndpoint = frame.src_endpoint;
      diagnostic.destinationEndpoint = frame.dst_endpoint;
      const uint8_t headerSize = frame.asdu_length && (frame.asdu[0] & 0x04) ? 5 : 3;
      diagnostic.result = S_ZB_TUYA_BAD_ZCL;
      if (frame.status != 0 || frame.profile_id != ESP_ZB_AF_HA_PROFILE_ID) {
        diagnostic.result = S_ZB_TUYA_BAD_APS;
      } else if (frame.dst_endpoint != 1 || !frame.src_endpoint) {
        diagnostic.result = S_ZB_TUYA_BAD_EP;
      } else if (frame.asdu_length >= headerSize && (frame.asdu[0] & 0x03) == 0x01) {
        const uint8_t command = frame.asdu[headerSize - 1];
        uint16_t offset = 0;
        if (ZigbeeTuya::gatewayStatusRequested(frame.asdu, frame.asdu_length)) {
          diagnostic.result = S_ZB_TUYA_STATUS;
        } else if (command != 0x01 && command != 0x02) {
          diagnostic.result = S_ZB_TUYA_BAD_CMD;
        } else if (!ZigbeeTuya::begin(frame.asdu, frame.asdu_length, &offset)) {
          diagnostic.result = S_ZB_TUYA_BAD_REPORT;
        } else {
          diagnostic.result = S_ZB_TUYA_BAD_TYPES;
          for (uint16_t i = 0; offset < frame.asdu_length && i < frame.asdu_length / 4; ++i) {
            if (frame.asdu_length - offset < 4) {
              diagnostic.result = S_ZB_TUYA_BAD_DP;
              break;
            }
            const uint8_t type = frame.asdu[offset + 1];
            const uint16_t length = (static_cast<uint16_t>(frame.asdu[offset + 2]) << 8) |
                                    frame.asdu[offset + 3];
            offset += 4;
            if (!length || length > frame.asdu_length - offset) {
              diagnostic.result = S_ZB_TUYA_BAD_LENGTH;
              break;
            }
            if (length <= 4 && (type == 0x01 || type == 0x02 || type == 0x04)) {
              ++diagnostic.decodedCount;
              diagnostic.result = S_ZB_TUYA_OK;
            }
            offset += length;
          }
        }
      }
      portENTER_CRITICAL(&readingsLock);
      if (discoveryPresent && memcmp(discovered.ieee, ieee, sizeof(ieee)) == 0) {
        discovered.tuyaDiagnostic = diagnostic;
      }
      portEXIT_CRITICAL(&readingsLock);
    }
  }
  if (frame.status == 0 && frame.profile_id == ESP_ZB_AF_HA_PROFILE_ID &&
      frame.src_endpoint && frame.asdu && frame.asdu_length >= 3 &&
      (frame.asdu[0] & 0x03) == 0x01) {
    const uint8_t headerSize = (frame.asdu[0] & 0x04) ? 5 : 3;
    if (frame.asdu_length >= headerSize) {
      ZigbeeBridge::LastCommand command = {};
      command.nwk = frame.src_short_addr;
      command.cluster = frame.cluster_id;
      command.endpoint = frame.src_endpoint;
      command.sequence = frame.asdu[headerSize - 2];
      command.command = frame.asdu[headerSize - 1];
      command.payloadLength = frame.asdu_length - headerSize;
      command.capturedLength = command.payloadLength > sizeof(command.payload)
                                   ? sizeof(command.payload) : command.payloadLength;
      memcpy(command.payload, frame.asdu + headerSize, command.capturedLength);
      const bool addressResolved =
          esp_zb_ieee_address_by_short(frame.src_short_addr, command.ieee) == ESP_OK;
      if (addressResolved && command.cluster == 0x0500 && command.command == 0x00 &&
          (frame.asdu[0] & 0x08) && command.capturedLength >= 6) {
        const uint16_t zoneStatus = command.payload[0] |
                                   (static_cast<uint16_t>(command.payload[1]) << 8);
        queueMeasurement(zoneStatus, true, command.endpoint, command.ieee,
                         0, 0x0500, 0x0002);
      }
      portENTER_CRITICAL(&readingsLock);
      command.serial = lastCommand.serial + 1;
      lastCommand = command;
      lastCommandPresent = true;
      bool captureDevice = discoveryPresent && memcmp(discovered.ieee, command.ieee, 8) == 0;
#ifdef SUPLA_ZIGBEE_GENERIC
      if (buttonLearning.active)
        captureDevice = memcmp(buttonLearning.ieee, command.ieee, 8) == 0;
#endif
      if (addressResolved && captureDevice) {
        deviceLastCommand = command;
        deviceLastCommandPresent = true;
      }
      portEXIT_CRITICAL(&readingsLock);
      const bool iasZoneCommand =
          command.cluster == 0x0500 && (frame.asdu[0] & 0x08) &&
          command.command <= 0x01;
      if (iasZoneCommand) {
        if (command.command == 0x00 && command.payloadLength >= 2)
          receiveIasZoneStatus(command.ieee, command.endpoint,
                               command.payload[0] | (command.payload[1] << 8));
        else if (command.command == 0x01) {
          portENTER_CRITICAL(&readingsLock);
          iasEnrollAddress = frame.src_short_addr;
          iasEnrollEndpoint = frame.src_endpoint;
          iasEnrollSequence = command.sequence;
          iasEnrollPending = true;
          portEXIT_CRITICAL(&readingsLock);
        }
      }
      const int stored = findRecord(command.ieee, frame.src_endpoint);
      const bool matched = dispatchLearnedCommand(command);
#ifdef SUPLA_ZIGBEE_GENERIC
      if (command.cluster != ZigbeeTuya::kCluster)
        observeGenericCommand(command, !iasZoneCommand);
#endif
      if (!matched && !iasZoneCommand)
#ifdef SUPLA_ZIGBEE_GENERIC
        SUPLA_LOG_DEBUG("Unmapped Zigbee command %02X%02X%02X%02X%02X%02X%02X%02X ep=%u cluster=0x%04X cmd=0x%02X len=%u first=0x%02X",
#else
        SUPLA_LOG_DEBUG("Unmapped Zigbee button %02X%02X%02X%02X%02X%02X%02X%02X ep=%u cluster=0x%04X cmd=0x%02X len=%u first=0x%02X",
#endif
                        command.ieee[7], command.ieee[6], command.ieee[5], command.ieee[4],
                        command.ieee[3], command.ieee[2], command.ieee[1], command.ieee[0],
                        command.endpoint, command.cluster, command.command,
                        command.payloadLength, command.payloadLength ? command.payload[0] : 0);
      const auto *definition = stored >= 0
                                   ? ZigbeeDefinitions::byProfileId(records[stored].profileId)
                                   : nullptr;
      if (definition && definition->buttonProtocol !=
                            ZigbeeDefinitions::ButtonProtocol::None) {
        ZigbeeEvent event = {};
        memcpy(event.ieee, command.ieee, sizeof(event.ieee));
        event.endpoint = frame.src_endpoint;
        event.recordIndex = stored >= 0 ? static_cast<uint8_t>(stored) : 0xFF;
        ZigbeeDefinitions::ButtonAction buttonAction = {};
        if (ZigbeeDefinitions::decodeButton(*definition, command.cluster,
                                            command.command, command.payload,
                                            command.payloadLength,
                                            frame.src_endpoint, &event.button,
                                            &buttonAction)) {
          event.event = buttonAction == ZigbeeDefinitions::ButtonAction::Single
                            ? LocalEvent::SinglePress
                        : buttonAction == ZigbeeDefinitions::ButtonAction::Double
                            ? LocalEvent::DoublePress : LocalEvent::Hold;
          queueZigbeeEvent(event);
        }
      }
    }
  }
  if (frame.status == 0 && frame.asdu && frame.asdu_length) {
    uint8_t ieee[8] = {};
    if (esp_zb_ieee_address_by_short(frame.src_short_addr, ieee) == ESP_OK)
      ZigbeeInterview::onReport(ieee, frame.src_short_addr);
  }
  receiveStandardZcl(frame);
  if (frame.status == 0 && frame.asdu)
    ZigbeeInterview::onBasicFrame(frame.src_short_addr, frame.src_endpoint,
                                 frame.profile_id, frame.cluster_id,
                                 frame.asdu, frame.asdu_length);
  if (frame.status == 0 && frame.profile_id == 0 &&
      frame.cluster_id == kDeviceAnnounceCluster && frame.asdu &&
      frame.asdu_length >= 12) {
    NetworkEvent event = {};
    event.type = NetworkEventType::Announce;
    event.nwk = frame.asdu[1] | (static_cast<uint16_t>(frame.asdu[2]) << 8);
    memcpy(event.ieee, frame.asdu + 3, 8);
    event.flags = frame.asdu[11];
    const uint8_t emptyIeee[8] = {};
    if (event.nwk != 0xFFFF && memcmp(event.ieee, emptyIeee, 8) != 0)
      queueNetworkEvent(event);
  }
  if (receiveTuya(frame)) return true;
  return zb_apsde_data_indication_handler(frame);
}
}  // namespace

namespace ZigbeeBridge {
void loadPortableSensorProfiles();
bool requestMeteringDiagnostics(const uint8_t ieee[8], uint8_t endpoint,
                               uint16_t cluster, uint16_t attribute, bool automatic) {
  ZigbeeInterview::Info info = {};
  if (!ieee || !endpoint || !isReady() || !ZigbeeInterview::get(ieee, &info)) return false;
  bool supported = false;
  uint8_t clusters = 0;
  for (uint8_t i = 0; i < info.endpointCount; ++i)
    if (info.endpoints[i].id == endpoint && info.endpoints[i].profileId == 0x0104) {
      if (cluster != 0xFFFF) { supported = true; clusters = 1; break; }
      for (uint8_t j = 0; j < info.endpoints[i].inputCount; ++j) {
        supported |= info.endpoints[i].input[j] == 0x0702 || info.endpoints[i].input[j] == 0x0B04;
        if (info.endpoints[i].input[j] == 0x0B04) clusters |= 1;
        if (info.endpoints[i].input[j] == 0x0702) clusters |= 2;
      }
    }
  if (!supported && cluster == 0xFFFF && !info.hasDetails &&
      findRecord(ieee, endpoint, MeasurementType::ElectricityMeter) >= 0) {
    supported = true;
    clusters = 3;
  }
  if (!supported) return false;
  portENTER_CRITICAL(&readingsLock);
  if (meteringReadStep < 2 || meteringPending) {
    portEXIT_CRITICAL(&readingsLock);
    return false;
  }
  if (automatic && meteringSelected && discoveryPresent &&
      findRecord(discovered.ieee, discovered.endpoint) < 0 &&
      memcmp(discovered.ieee, ieee, 8) != 0) {
    portEXIT_CRITICAL(&readingsLock);
    return false;
  }
  if (!automatic && findRecord(ieee, endpoint) < 0) {
    if (!discoveryPresent || memcmp(discovered.ieee, ieee, 8) != 0 || discovered.endpoint != endpoint) {
      discovered = {};
      deviceLastCommandPresent = false;
    }
    memcpy(discovered.ieee, ieee, 8);
    discovered.endpoint = endpoint;
    memcpy(discovered.manufacturer, info.manufacturer, sizeof(discovered.manufacturer));
    memcpy(discovered.model, info.model, sizeof(discovered.model));
    discoveredShortAddress = info.nwk;
    discoveryPresent = true;
    meteringSelected = true;
  }
  memcpy(meteringIeee, ieee, 8);
  meteringEndpoint = endpoint;
  if (cluster != 0xFFFF) {
    meteringDiagnosticCount = 1;
    meteringDiagnostics[0] = {};
    meteringDiagnostics[0].cluster = cluster;
    meteringDiagnostics[0].attribute = attribute;
    meteringDiagnostics[0].status = 0xFF;
  } else {
    const uint16_t attributes[] = {0x0505, 0x0508, 0x050B, 0x0600, 0x0601, 0x0602,
                                  0x0603, 0x0604, 0x0605, 0x0000, 0x0300, 0x0301, 0x0302, 0x0303};
    meteringDiagnosticCount = 14;
    for (uint8_t i = 0; i < meteringDiagnosticCount; ++i) {
      meteringDiagnostics[i] = {};
      meteringDiagnostics[i].cluster = i < 9 ? 0x0B04 : 0x0702;
      meteringDiagnostics[i].attribute = attributes[i];
      meteringDiagnostics[i].status = (clusters & (i < 9 ? 1 : 2)) ? 0xFF : 0xFD;
    }
  }
  meteringReadStep = 0;
  meteringSent = 0;
  meteringPending = 0;
  meteringReadEligible = 0;
  meteringReadAt = millis();
  meteringClusters = clusters;
  portEXIT_CRITICAL(&readingsLock);
  SUPLA_LOG_DEBUG("Zigbee Meter: t=%lu ms IEEE=%02X%02X%02X%02X%02X%02X%02X%02X EP=%u scheduled clusters=0x%02X timeout=%lu ms",
                  static_cast<unsigned long>(millis()), ieee[7], ieee[6], ieee[5], ieee[4],
                  ieee[3], ieee[2], ieee[1], ieee[0], endpoint, clusters,
                  static_cast<unsigned long>(kZclReadTimeoutMs));
  return true;
}

bool getMeteringDiagnostic(const uint8_t ieee[8], uint8_t endpoint,
                          uint8_t index, MeteringDiagnostic *value) {
  if (!value || index >= sizeof(meteringDiagnostics) / sizeof(meteringDiagnostics[0])) return false;
  portENTER_CRITICAL(&readingsLock);
  const bool matches = index < meteringDiagnosticCount && endpoint == meteringEndpoint && memcmp(ieee, meteringIeee, 8) == 0;
  if (matches) *value = meteringDiagnostics[index];
  portEXIT_CRITICAL(&readingsLock);
  return matches;
}
void loadAssignments() {
  if (!assignmentsLoaded) {
    assignmentsLoaded = true;
    configWritable = loadConfig();
    if (configWritable && configNeedsMigration) {
      if (saveConfig()) configNeedsMigration = false;
      else SUPLA_LOG_ERROR("Zigbee config migration save failed");
    }
    if (!configWritable)
      SUPLA_LOG_ERROR("Zigbee config load failed; saving disabled until restart");
    loadPortableSensorProfiles();
  }
}

bool isChannelAssigned(uint8_t channel) {
  loadAssignments();
  return recordUsesChannel(channel);
}

void begin() {
  loadAssignments();
  static ZigbeeSubdevice *zigbeeSubdevices[kMaxSensors] = {};
  for (uint8_t i = 0; i < kMaxSensors; ++i) localActionSlots[i] = i;
  for (uint8_t i = 0; i < recordCount; ++i) {
    const SensorRecord &record = records[i];
    const uint8_t channel = record.channel;
    if (channelUsed(channel)) {
      SUPLA_LOG_WARNING("Zigbee channel %u already in use", channel);
      continue;
    }
    Supla::Channel *suplaChannel = nullptr;
    if (record.measurementType == MeasurementType::Lighting) {
      lights[i] = new ZigbeeLighting(record.ieee, record.endpoint);
      suplaChannel = lights[i]->getChannel();
    } else
    if (record.measurementType == MeasurementType::ElectricityMeter) {
      electricityMeters[i] = new Supla::Sensor::OnePhaseElectricityMeter;
      suplaChannel = electricityMeters[i]->getChannel();
      suplaChannel->setStateOffline();
    } else if (record.measurementType == MeasurementType::Relay) {
      relays[i] = new ZigbeeRelay(record.ieee, record.endpoint);
      suplaChannel = relays[i]->getChannel();
    } else
    if (record.measurementType == MeasurementType::Temperature) {
      auto &sensor = thermometers[i];
      sensor = new Supla::Sensor::VirtualThermometer;
      suplaChannel = sensor->getChannel();
    } else if (record.measurementType == MeasurementType::Humidity) {
      auto &sensor = hygrometers[i];
      sensor = new Supla::Sensor::VirtualHygroMeter;
      suplaChannel = sensor->getChannel();
    } else if (record.measurementType == MeasurementType::VirtualBinary ||
               record.measurementType == MeasurementType::IasTamper) {
      auto &binarySensor = binarySensors[i];
      binarySensor = new Supla::Sensor::VirtualBinary(true);
      suplaChannel = binarySensor->getChannel();
      binaryInitialReads[i] = {};
      binaryValueReceived[i] = false;
      suplaChannel->setDefaultFunction(record.measurementType == MeasurementType::VirtualBinary &&
                                               record.profileId < profileCount
          ? profiles[record.profileId].binaryFunction
          : SUPLA_CHANNELFNC_BINARY_SENSOR);
      if (record.measurementType == MeasurementType::IasTamper)
        suplaChannel->setStateOffline();
    } else if (record.measurementType == MeasurementType::Kpop) {
      auto &measurement = kpopSensors[i];
      measurement = new Supla::Sensor::GeneralPurposeMeasurement;
      const auto *definition = ZigbeeDefinitions::byProfileId(record.profileId);
      const uint8_t unit = record.profileId < profileCount
          ? profiles[record.profileId].kpopUnit
          : definition ? definition->kpopUnit : 0;
      if (unit == 1) measurement->setDefaultUnitAfterValue("lx");
      else if (unit == 2) measurement->setDefaultUnitAfterValue("\xC2\xB0" "C");
      else if (unit == 3) measurement->setDefaultUnitAfterValue("%");
      suplaChannel = measurement->getChannel();
    } else if (record.measurementType == MeasurementType::ActionTrigger) {
      auto &trigger = buttonTriggers[i];
      trigger = new Supla::Control::ActionTrigger;
      trigger->activateAction(Supla::SEND_AT_SHORT_PRESS_x1);
      trigger->activateAction(Supla::SEND_AT_SHORT_PRESS_x2);
      trigger->activateAction(Supla::SEND_AT_HOLD);
      suplaChannel = trigger->getChannel();
    } else {
      auto &sensor = sensors[i];
      sensor = new Supla::Sensor::VirtualThermHygroMeter;
      suplaChannel = sensor->getChannel();
    }
    climateStartup[i] = 0;
    if (thermometers[i] || hygrometers[i] || sensors[i]) suplaChannel->setStateOffline();
    suplaChannel->setChannelNumber(channel);
    if (isZigbeeSubdeviceIdAvailable(record.subDeviceId)) {
      suplaChannel->setSubDeviceId(record.subDeviceId);
      if (!zigbeeSubdevices[i])
        zigbeeSubdevices[i] =
            new ZigbeeSubdevice(record.subDeviceId, record.ieee);
    } else {
      SUPLA_LOG_WARNING("Zigbee subdevice ID %u unavailable",
                        record.subDeviceId);
    }
    const auto *definition = ZigbeeDefinitions::byProfileId(record.profileId);
    const uint8_t batteryDp = record.profileId < profileCount
                                  ? profiles[record.profileId].batteryDp
                                  : (definition ? definition->batteryDp : 0);
    if (batteryDp) {
      suplaChannel->setBatteryPowered(true);
    }
    if (record.measurementType == MeasurementType::ActionTrigger ||
        record.measurementType == MeasurementType::VirtualBinary) {
      const bool binarySource =
          record.measurementType == MeasurementType::VirtualBinary;
      const LocalEvent buttonEvents[] = {LocalEvent::SinglePress,
                                         LocalEvent::DoublePress,
                                         LocalEvent::Hold};
      const LocalEvent binaryEvents[] = {LocalEvent::BinaryActive,
                                         LocalEvent::BinaryInactive};
      const uint16_t actions[] = {0, Supla::TURN_ON, Supla::TURN_OFF,
                                  Supla::TOGGLE};
      for (uint8_t event = 0; event < (binarySource ? 2 : 3); ++event) {
        const auto &binding = record.localBindings[event];
        if (binding.command == LocalCommand::None) continue;
        auto *target = cm.getLocalActionTarget(binding.targetChannel);
        if (target)
          localActions[i].addAction(actions[static_cast<uint8_t>(binding.command)],
                                    target,
                                    suplaEvent(binarySource ? binaryEvents[event]
                                                            : buttonEvents[event]),
                                    true);
      }
    }
  }
  for (uint8_t i = 0; i < recordCount; ++i) {
    if (!relays[i]) continue;
    for (uint8_t j = 0; j < recordCount; ++j) {
      if (electricityMeters[j] && records[i].endpoint == records[j].endpoint &&
          memcmp(records[i].ieee, records[j].ieee, 8) == 0) {
        relays[i]->setDefaultRelatedMeterChannelNo(records[j].channel);
        break;
      }
    }
  }
  endpoint.setManufacturerAndModel("Supla", "ZigbeeBridge");
  endpoint.allowMultipleBinding(true);
  endpoint.onTempReceiveWithSource(receiveTemperature);
  endpoint.onHumidityReceiveWithSource(receiveHumidity);
  Zigbee.addEndpoint(&endpoint);
  Zigbee.allowMultiEndpointBinding(true);
  Zigbee.addEndpoint(&basicClientEndpoint);
}

void loop() {
  processNetworkEvents();
  if (SuplaDevice.getDeviceMode() == Supla::DEVICE_MODE_CONFIG &&
      !hasLocalBindings()) {
    if (stackStarted && !stackStopped) {
      Zigbee.stop();
      stackStopped = true;
      pairingAllowed = false;
      SUPLA_LOG_INFO("Zigbee paused in configuration mode");
    }
  } else if (SuplaDevice.getDeviceMode() == Supla::DEVICE_MODE_NORMAL ||
             hasLocalBindings()) {
    if (!stackAttempted) {
      stackAttempted = true;
      const uint32_t heapBefore = ESP.getFreeHeap();
      if (esp_coex_wifi_i154_enable() != ESP_OK)
        SUPLA_LOG_WARNING("WiFi/Zigbee coexistence setup unavailable");
      stackStarted = Zigbee.begin(ZIGBEE_COORDINATOR);
      if (!stackStarted) {
        SUPLA_LOG_ERROR("Zigbee coordinator failed to start");
      } else {
        esp_zb_aps_data_indication_handler_register(apsHandler);
        esp_zb_aps_data_confirm_handler_register(apsConfirmHandler);
        esp_zb_secur_link_key_exchange_required_set(false);
        const uint32_t staticBuffers = sizeof(records) + sizeof(latest) +
            sizeof(sensors) + sizeof(thermometers) + sizeof(hygrometers) +
            sizeof(pending) + sizeof(profiles) + sizeof(networkQueue) +
            sizeof(eventQueue) + sizeof(localActions) +
            sizeof(discovered) + ZigbeeInterview::staticStorageBytes();
        SUPLA_LOG_INFO("Zigbee coordinator started: heap %u -> %u B, static buffers %u B",
                       static_cast<unsigned>(heapBefore),
                       static_cast<unsigned>(ESP.getFreeHeap()),
                       static_cast<unsigned>(staticBuffers));
      }
    } else if (stackStarted && stackStopped) {
      Zigbee.start();
      stackStopped = false;
      SUPLA_LOG_INFO("Zigbee resumed");
    }
  }

  if (pairingAllowed && static_cast<int32_t>(millis() - pairingUntil) >= 0)
    closePairing();
  if (pairingClosePending && stackStarted && !stackStopped &&
      esp_zb_lock_acquire(0)) {
    Zigbee.closeNetwork();
    esp_zb_lock_release();
    pairingClosePending = false;
  }
  ZigbeeInterview::loop(stackStarted && !stackStopped && !restartScheduled);
  ZigbeeInterview::Info interview = {};
  const bool interviewCompleted =
      ZigbeeInterview::getLastCompleted(&appliedInterviewGeneration, &interview);
  if (interviewCompleted) {
    const char *state = interview.state == ZigbeeInterview::State::Ready
                            ? "Ready"
                            : interview.state == ZigbeeInterview::State::Partial
                                  ? "Partial" : "Failed";
    SUPLA_LOG_INFO("Zigbee interview %s: NWK=0x%04X, endpoints=%u, duration=%u ms, heap=%u B",
                   state, static_cast<unsigned>(interview.nwk),
                   static_cast<unsigned>(interview.endpointCount),
                   static_cast<unsigned>(interview.durationMs),
                   static_cast<unsigned>(ESP.getFreeHeap()));
  }
  static uint32_t batteryCommandSerial = 0;
  static uint32_t lastBatteryRequest = 0;
  if (stackStarted && !stackStopped && !restartScheduled) {
    LastCommand command = {};
    if (getLastCommand(&command) && command.serial != batteryCommandSerial) {
      batteryCommandSerial = command.serial;
      bool awaitingBattery = false;
      portENTER_CRITICAL(&readingsLock);
      awaitingBattery = discoveryPresent && !discovered.hasBattery &&
                        memcmp(discovered.ieee, command.ieee, 8) == 0;
      portEXIT_CRITICAL(&readingsLock);
      if (awaitingBattery && static_cast<uint32_t>(millis() - lastBatteryRequest) >= 3000) {
        ZigbeeInterview::Info batteryDevice = {};
        if (ZigbeeInterview::get(command.ieee, &batteryDevice)) {
          batteryDevice.nwk = command.nwk;
          requestBattery(batteryDevice);
          lastBatteryRequest = millis();
        }
      }
    }
  }
  if (interviewCompleted && interview.endpointCount) {
    for (uint8_t i = 0; i < interview.endpointCount; ++i) {
      const auto &ep = interview.endpoints[i];
      if (!ep.described || ep.profileId != 0x0104) continue;
      bool metering = false;
      for (uint8_t j = 0; j < ep.inputCount; ++j)
        metering |= ep.input[j] == 0x0702 || ep.input[j] == 0x0B04;
      if (metering && requestMeteringDiagnostics(interview.ieee, ep.id, 0xFFFF, 0, true)) break;
    }
    if (isPairingOpen()) pairingDetected = true;
    const auto *definition = ZigbeeDefinitions::find(interview);
#ifdef SUPLA_ZIGBEE_GENERIC
    if (!definition &&
        findStoredProfile(interview.manufacturer, interview.model) < 0) {
      SUPLA_LOG_INFO("Zigbee device discovered: NWK=0x%04X Manufacturer=%s Model=%s",
                     static_cast<unsigned>(interview.nwk),
                     interview.manufacturer[0] ? interview.manufacturer : "unknown",
                     interview.model[0] ? interview.model : "unknown");
      SUPLA_LOG_INFO("Recognition: GENERIC_CLUSTER_DETECTION (declared candidates)");
      if (interview.hasPowerSource)
        SUPLA_LOG_INFO("Basic power source: 0x%02X", interview.powerSource);
      if (interview.truncated)
        SUPLA_LOG_WARNING("Zigbee descriptor details limited to %u endpoints / %u clusters per direction",
                          ZigbeeInterview::kMaxEndpoints, ZigbeeInterview::kMaxClusters);
      for (uint8_t i = 0; i < interview.endpointCount; ++i) {
        const auto &ep = interview.endpoints[i];
        SUPLA_LOG_INFO("Endpoint %u Profile=0x%04X Device ID=0x%04X described=%u",
                       ep.id, ep.profileId, ep.deviceId, ep.described);
        for (uint8_t j = 0; j < ep.inputCount; ++j)
          SUPLA_LOG_INFO("Input cluster: 0x%04X %s", ep.input[j],
                         ZigbeeCapabilities::clusterName(ep.input[j]));
        for (uint8_t j = 0; j < ep.outputCount; ++j)
          SUPLA_LOG_INFO("Output cluster: 0x%04X %s", ep.output[j],
                         ZigbeeCapabilities::clusterName(ep.output[j]));
      }
      for (uint8_t i = 0; i < interview.capabilityCount; ++i) {
        const auto &capability = interview.capabilities[i];
        if (capability.candidates & ZigbeeCapabilities::Temperature)
          SUPLA_LOG_INFO("Endpoint %u candidate: Temperature", capability.endpoint);
        if (capability.candidates & ZigbeeCapabilities::Humidity)
          SUPLA_LOG_INFO("Endpoint %u candidate: Humidity", capability.endpoint);
        if (capability.candidates & ZigbeeCapabilities::Battery)
          SUPLA_LOG_INFO("Endpoint %u candidate: Battery", capability.endpoint);
        for (uint8_t bit = 1; bit <= 64; bit <<= 1)
          if (capability.genericCandidates & bit)
            SUPLA_LOG_INFO("Endpoint %u candidate: %s", capability.endpoint,
                           ZigbeeCapabilities::genericName(bit));
      }
    }
#endif
    uint8_t sourceEndpoint = 0;
    if (definition && definition->buttonProtocol !=
                          ZigbeeDefinitions::ButtonProtocol::None)
      for (uint8_t i = 0; i < interview.endpointCount && !sourceEndpoint; ++i)
        for (uint8_t j = 0; j < interview.endpoints[i].outputCount; ++j)
          if (interview.endpoints[i].output[j] == 0x0006) {
            sourceEndpoint = interview.endpoints[i].id;
            break;
          }
    for (uint8_t i = 0; i < interview.endpointCount; ++i)
      if (!sourceEndpoint && interview.endpoints[i].id != 242 &&
          interview.endpoints[i].described) {
        sourceEndpoint = interview.endpoints[i].id;
        break;
      }
    if (!sourceEndpoint) sourceEndpoint = interview.endpoints[0].id;
#ifdef SUPLA_ZIGBEE_GENERIC
    bool preserveDiscovery = false;
    portENTER_CRITICAL(&readingsLock);
    preserveDiscovery = discoveryPresent &&
        memcmp(discovered.ieee, interview.ieee, 8) != 0 &&
        findRecord(discovered.ieee, discovered.endpoint) < 0 &&
        (findRecord(interview.ieee, sourceEndpoint) >= 0 || meteringSelected);
    portEXIT_CRITICAL(&readingsLock);
    if (!preserveDiscovery) {
#endif
    portENTER_CRITICAL(&readingsLock);
    if (!discoveryPresent || discovered.endpoint != sourceEndpoint ||
        memcmp(discovered.ieee, interview.ieee, sizeof(interview.ieee)) != 0) {
      discovered = {};
      deviceLastCommandPresent = false;
      memcpy(discovered.ieee, interview.ieee, sizeof(interview.ieee));
      discovered.endpoint = sourceEndpoint;
    }
    discoveredShortAddress = interview.nwk;
    discoveryPresent = true;
    memcpy(discovered.manufacturer, interview.manufacturer,
           sizeof(discovered.manufacturer));
    memcpy(discovered.model, interview.model, sizeof(discovered.model));
    discovered.recognized =
        findStoredProfile(discovered.manufacturer, discovered.model) >= 0 ||
        definition != nullptr;
    if (definition && (definition->flags & ZigbeeDefinitions::Query))
      tuyaQueryPending = true;
    portEXIT_CRITICAL(&readingsLock);
#ifdef SUPLA_ZIGBEE_GENERIC
    }
#endif
    if ((interview.manufacturer[0] || interview.model[0]) && !saveConfig())
      SUPLA_LOG_WARNING("Zigbee interview save failed");
    requestBattery(interview);
    if (definition && definition->buttonProtocol !=
                          ZigbeeDefinitions::ButtonProtocol::None &&
        findRecord(interview.ieee, sourceEndpoint) < 0 &&
        !ZigbeeBridge::addDiscovered(interview.ieee, sourceEndpoint))
      SUPLA_LOG_WARNING("Zigbee button could not be added to SUPLA");
  }
  if (stackStarted && !stackStopped && tuyaGatewayStatusPending &&
      esp_zb_lock_acquire(0)) {
    uint16_t address = 0xFFFF;
    uint8_t endpoint = 0;
    uint8_t sequence = 0;
    portENTER_CRITICAL(&readingsLock);
    if (tuyaGatewayStatusPending) {
      address = tuyaGatewayStatusAddress;
      endpoint = tuyaGatewayStatusEndpoint;
      sequence = tuyaGatewayStatusSequence;
      tuyaGatewayStatusPending = false;
    }
    portEXIT_CRITICAL(&readingsLock);
    if (!ZigbeeTuya::sendGatewayStatusLocked(address, endpoint, sequence))
      SUPLA_LOG_WARNING("Tuya gateway status response failed");
    esp_zb_lock_release();
  }
  if (stackStarted && !stackStopped && iasEnrollPending &&
      esp_zb_lock_acquire(0)) {
    uint16_t address = 0xFFFF;
    uint8_t endpoint = 0;
    uint8_t sequence = 0;
    portENTER_CRITICAL(&readingsLock);
    if (iasEnrollPending) {
      address = iasEnrollAddress;
      endpoint = iasEnrollEndpoint;
      sequence = iasEnrollSequence;
      iasEnrollPending = false;
    }
    portEXIT_CRITICAL(&readingsLock);
    if (sendIasEnrollLocked(address, endpoint, sequence))
      SUPLA_LOG_INFO("Zigbee IAS zone enrolled: NWK=0x%04X", address);
    else
      SUPLA_LOG_WARNING("Zigbee IAS zone enroll response failed");
    esp_zb_lock_release();
  }
  if (stackStarted && !stackStopped && tuyaQueryPending &&
      esp_zb_lock_acquire(0)) {
    uint16_t address = 0xFFFF;
    uint8_t sourceEndpoint = 0;
    portENTER_CRITICAL(&readingsLock);
    if (tuyaQueryPending) {
      address = discoveredShortAddress;
      sourceEndpoint = discovered.endpoint;
      tuyaQueryPending = false;
    }
    portEXIT_CRITICAL(&readingsLock);
    if (address != 0xFFFF && sourceEndpoint) {
      if (ZigbeeTuya::sendQueryLocked(address, sourceEndpoint))
        SUPLA_LOG_INFO("Requested Tuya temperature and humidity data");
      else
        SUPLA_LOG_WARNING("Tuya data request failed");
    }
    esp_zb_lock_release();
  }
  if (leavePending && stackStarted && !stackStopped && esp_zb_lock_acquire(0)) {
    const uint16_t shortAddress = esp_zb_address_short_by_ieee(leavingIeee);
    if (shortAddress != 0xFFFF) {
      esp_zb_zdo_mgmt_leave_req_param_t request = {};
      request.dst_nwk_addr = shortAddress;
      memcpy(request.device_address, leavingIeee, sizeof(leavingIeee));
      request.rejoin = 0;
      esp_zb_zdo_device_leave_req(&request, leaveCallback, nullptr);
    } else {
      SUPLA_LOG_WARNING("Zigbee device offline; only local mapping removed");
    }
    esp_zb_lock_release();
    leavePending = false;
  }
  if (restartScheduled) return;

  uint8_t expiredIeee[8] = {}, expiredEndpoint = 0, expiredCount = 0;
  uint16_t expiredClusters[14], expiredAttributes[14];
  uint8_t expiredSequences[14];
  bool expiredResponse = false;
  uint8_t retryIeee[8], retryEndpoint = 0;
  portENTER_CRITICAL(&readingsLock);
  if ((meteringReadStep < 2 || meteringPending) && millis() - meteringReadAt >= kZclReadTimeoutMs) {
    memcpy(expiredIeee, meteringIeee, 8);
    expiredEndpoint = meteringEndpoint;
    expiredResponse = meteringPending != 0;
    for (uint8_t i = 0; i < meteringDiagnosticCount; ++i)
      if ((meteringPending & (1U << i)) || (!meteringPending && meteringDiagnostics[i].status == 0xFF)) {
        auto &value = meteringDiagnostics[i];
        expiredClusters[expiredCount] = value.cluster;
        expiredAttributes[expiredCount] = value.attribute;
        expiredSequences[expiredCount++] = expiredResponse ? meteringSequences[value.cluster == meteringDiagnostics[0].cluster ? 0 : 1] : 0;
        value.status = 0xFE;
      }
    if (!meteringPending) meteringReadStep = 2;
    meteringPending = 0;
    meteringReadAt = millis();
  }
  if (meteringReadStep == 2 && !meteringPending) {
    const int meter = findRecord(meteringIeee, meteringEndpoint, MeasurementType::ElectricityMeter);
    if (meter >= 0 && electricityMeters[meter] && meterReadings[meter].requested && !meterReadings[meter].retries)
      for (uint8_t i = 0; i < meteringDiagnosticCount; ++i) {
        const auto &value = meteringDiagnostics[i];
        if (value.status == 0xFE &&
            ((value.cluster == 0x0B04 && (value.attribute == 0x0505 || value.attribute == 0x0508 || value.attribute == 0x050B)) ||
             (value.cluster == 0x0702 && value.attribute == 0x0000))) {
          meterReadings[meter].requested = false;
          meterReadings[meter].refreshAt = millis();
          meterReadings[meter].retries = 1;
          memcpy(retryIeee, meteringIeee, 8);
          retryEndpoint = meteringEndpoint;
          break;
        }
      }
  }
  portEXIT_CRITICAL(&readingsLock);
  for (uint8_t i = 0; i < expiredCount; ++i)
    SUPLA_LOG_DEBUG("Zigbee Meter: t=%lu ms IEEE=%02X%02X%02X%02X%02X%02X%02X%02X EP=%u cluster=0x%04X attribute=0x%04X seq=%u Read %s timeout",
                    static_cast<unsigned long>(millis()), expiredIeee[7], expiredIeee[6], expiredIeee[5], expiredIeee[4],
                    expiredIeee[3], expiredIeee[2], expiredIeee[1], expiredIeee[0], expiredEndpoint,
                    expiredClusters[i], expiredAttributes[i], expiredSequences[i], expiredResponse ? "response" : "send");
  if (retryEndpoint)
    SUPLA_LOG_DEBUG("Zigbee Meter: t=%lu ms IEEE=%02X%02X%02X%02X%02X%02X%02X%02X EP=%u missing measurement retry=1 delay=1000 ms",
                    static_cast<unsigned long>(millis()), retryIeee[7], retryIeee[6], retryIeee[5], retryIeee[4],
                    retryIeee[3], retryIeee[2], retryIeee[1], retryIeee[0], retryEndpoint);

  portENTER_CRITICAL(&readingsLock);
  const int previousMeter = findRecord(meteringIeee, meteringEndpoint, MeasurementType::ElectricityMeter);
  portEXIT_CRITICAL(&readingsLock);
  for (uint8_t offset = 0; offset < recordCount; ++offset) {
    const uint8_t i = (previousMeter + 1 + offset) % recordCount;
    auto *meter = electricityMeters[i];
    if (!meter) continue;
    MeterReading reading;
    portENTER_CRITICAL(&readingsLock);
    reading = meterReadings[i];
    meterReadings[i].pending = false;
    const bool meteringIdle = meteringReadStep == 2 && !meteringPending;
    bool switching = false;
    for (uint8_t j = 0; j < recordCount; ++j)
      if (relays[j] && records[j].endpoint == records[i].endpoint &&
          memcmp(records[j].ieee, records[i].ieee, 8) == 0)
        switching |= relays[j]->isSwitching();
    portEXIT_CRITICAL(&readingsLock);
    if (!switching && !reading.requested && (!reading.refreshAt || millis() - reading.refreshAt >= 1000) && meteringIdle) {
      for (uint8_t j = 0; j < ZigbeeInterview::deviceCount(); ++j) {
        ZigbeeInterview::NetworkDevice device = {};
        if (!ZigbeeInterview::getNetworkDevice(j, &device) ||
            memcmp(device.ieee, records[i].ieee, 8) != 0) continue;
        if (device.nwk != 0xFFFF &&
            (device.state == ZigbeeInterview::NetworkState::Joined ||
             device.state == ZigbeeInterview::NetworkState::Rejoined) &&
            requestMeteringDiagnostics(records[i].ieee, records[i].endpoint, 0xFFFF, 0, true)) {
          portENTER_CRITICAL(&readingsLock);
          if (meterReadings[i].refreshAt == reading.refreshAt)
            meterReadings[i].requested = true;
          portEXIT_CRITICAL(&readingsLock);
        }
        break;
      }
    }
    if (!reading.pending) continue;
    bool updated = false;
    if (reading.received & 1) {
      const uint64_t voltage = reading.raw[0] * reading.multiplier[0] * 100 / reading.divisor[0];
      if (voltage <= UINT16_MAX) {
        meter->setVoltage(0, voltage);
        updated = true;
      }
    }
    if (reading.received & 2) {
      const uint64_t current = reading.raw[1] * reading.multiplier[1] * 1000 / reading.divisor[1];
      if (current <= UINT32_MAX) {
        meter->setCurrent(0, current);
        updated = true;
      }
    }
    if (reading.received & 4) {
      meter->setPowerActive(0, static_cast<int64_t>(static_cast<int16_t>(reading.raw[2])) * reading.multiplier[2] * 100000 / reading.divisor[2]);
      updated = true;
    }
    if ((reading.received & 8) && reading.energyKwh && reading.raw[3] <= UINT64_MAX / reading.multiplier[3] / 100000) {
      meter->setFwdActEnergy(0, reading.raw[3] * reading.multiplier[3] * 100000 / reading.divisor[3]);
      updated = true;
    }
    if (updated) meter->getChannel()->setStateOnline();
  }

  portENTER_CRITICAL(&readingsLock);
  bool meteringReady = meteringReadStep < 2 && !meteringPending;
  if (meteringReady)
    for (uint8_t i = 0; i < recordCount; ++i)
      if (relays[i] && records[i].endpoint == meteringEndpoint &&
          memcmp(records[i].ieee, meteringIeee, 8) == 0 && relays[i]->isSwitching())
        meteringReady = false;
  portEXIT_CRITICAL(&readingsLock);
  if (meteringReady && isReady() && esp_zb_lock_acquire(0)) {
    uint8_t ieee[8] = {}, sourceEndpoint = 0, step = 2;
    uint16_t cluster = 0, attributes = 0;
    static uint8_t sequence = 0;
    uint8_t payload[21] = {0x00, 0, 0x00}, length = 3;
    portENTER_CRITICAL(&readingsLock);
    if (!meteringPending && meteringReadStep < 2 && !(meteringClusters & (1 << meteringReadStep)))
      ++meteringReadStep;
    if (!meteringPending && meteringReadStep < 2) {
      step = meteringReadStep;
      memcpy(ieee, meteringIeee, 8);
      sourceEndpoint = meteringEndpoint;
      cluster = meteringDiagnostics[step == 0 ? 0 : 9].cluster;
      payload[1] = sequence++;
      for (uint8_t i = 0; i < meteringDiagnosticCount; ++i) {
        const auto &value = meteringDiagnostics[i];
        if (value.cluster == cluster) {
          payload[length++] = value.attribute;
          payload[length++] = value.attribute >> 8;
          attributes |= 1U << i;
        }
      }
      meteringSequences[step] = payload[1];
      meteringSent |= 1 << step;
      meteringPending = attributes;
      meteringReadEligible |= attributes;
      meteringReadAt = millis();
    }
    portEXIT_CRITICAL(&readingsLock);
    if (step < 2) {
      const uint16_t nwk = esp_zb_address_short_by_ieee(ieee);
      portENTER_CRITICAL(&readingsLock);
      // A reused ZCL sequence must never match an older retained transaction.
      for (auto &transaction : meterReadTransactions)
        if (transaction.endpoint == sourceEndpoint && transaction.cluster == cluster &&
            transaction.sequence == payload[1] && memcmp(transaction.ieee, ieee, 8) == 0)
          transaction.eligible = 0;
      const uint32_t generation = ++meterReadGeneration;
      auto &transaction = meterReadTransactions[(generation - 1) % 8];
      transaction = {};
      memcpy(transaction.ieee, ieee, 8);
      transaction.endpoint = sourceEndpoint;
      transaction.cluster = cluster;
      transaction.sequence = payload[1];
      transaction.generation = generation;
      for (uint8_t i = 3; i < length; i += 2)
        transaction.attributes[transaction.count++] = payload[i] | (static_cast<uint16_t>(payload[i + 1]) << 8);
      transaction.eligible = (1U << transaction.count) - 1;
      portEXIT_CRITICAL(&readingsLock);
      const bool sent = nwk != 0xFFFF && sendZclLocked(nwk, sourceEndpoint, cluster, payload, length);
      portENTER_CRITICAL(&readingsLock);
      if (!sent) {
        transaction.eligible = 0;
        for (uint8_t i = 0; i < meteringDiagnosticCount; ++i)
          if (attributes & (1U << i)) meteringDiagnostics[i].status = 0xFE;
        meteringPending = 0;
        meteringReadEligible &= ~attributes;
        meteringSent &= ~(1 << step);
      }
      meteringReadStep = meteringDiagnosticCount == 1 ? 2 : step + 1;
      portEXIT_CRITICAL(&readingsLock);
      esp_zb_lock_release();
      for (uint8_t i = 3; i < length; i += 2)
        SUPLA_LOG_DEBUG("Zigbee Meter: t=%lu ms IEEE=%02X%02X%02X%02X%02X%02X%02X%02X NWK=0x%04X EP=%u cluster=0x%04X attribute=0x%04X seq=%u TX Read SDK=%s",
                        static_cast<unsigned long>(millis()), ieee[7], ieee[6], ieee[5], ieee[4],
                        ieee[3], ieee[2], ieee[1], ieee[0], nwk, sourceEndpoint, cluster,
                        payload[i] | (static_cast<uint16_t>(payload[i + 1]) << 8), payload[1],
                        sent ? "accepted" : (nwk == 0xFFFF ? "unknown NWK" : "failed"));
    } else {
      esp_zb_lock_release();
    }
  }

  for (uint8_t i = 0; i < ZigbeeInterview::deviceCount(); ++i) {
    ZigbeeInterview::NetworkDevice device = {};
    ZigbeeInterview::Info info = {};
    if (!ZigbeeInterview::getNetworkDevice(i, &device) ||
        !ZigbeeInterview::get(device.ieee, &info)) continue;
    const uint8_t powerSource = info.powerSource & 0x7F;
    const bool batteryPowered = info.hasPowerSource && powerSource == 3;
    bool alwaysPowered = info.hasPowerSource &&
                         (powerSource == 1 || powerSource == 2 ||
                          powerSource == 5 || powerSource == 6);
    for (uint8_t j = 0; j < recordCount; ++j)
      if (!batteryPowered && memcmp(records[j].ieee, device.ieee, 8) == 0 &&
          (records[j].measurementType == MeasurementType::Relay ||
           records[j].measurementType == MeasurementType::Lighting))
        alwaysPowered = true;
    const bool online = (!alwaysPowered || !device.transmissionFailed ||
                         millis() - device.lastSeen < kDeviceOfflineTimeoutMs ||
                         millis() - device.transmissionFailedAt < kZclReadTimeoutMs) && device.nwk != 0xFFFF &&
                        device.state != ZigbeeInterview::NetworkState::Saved &&
                        device.state != ZigbeeInterview::NetworkState::Left;
    for (uint8_t j = 0; j < recordCount; ++j)
      if (memcmp(records[j].ieee, device.ieee, 8) == 0)
        if (auto *channel = Supla::Channel::GetByChannelNumber(records[j].channel)) {
          const bool tamper = records[j].measurementType == MeasurementType::IasTamper;
          if (tamper ? !binarySensors[j] : !alwaysPowered) continue;
          if (!tamper && binarySensors[j] && !binaryValueReceived[j]) continue;
          const uint8_t required = sensors[j] ? 3 : thermometers[j] ? 1 : hygrometers[j] ? 2 : 0;
          if ((climateStartup[j] & required) != required) continue;
          if (online) channel->setStateOnline();
          else channel->setStateOffline();
        }
  }

  for (uint8_t i = 0; i < recordCount; ++i) {
    const uint8_t required = sensors[i] ? 3 : thermometers[i] ? 1 : hygrometers[i] ? 2 : 0;
    const auto &record = records[i];
    uint16_t cluster = 0;
    uint8_t sentBit = 0;
    for (uint8_t field = 0; field < 2; ++field) {
      const uint8_t bit = 1U << field;
      if (!(required & bit) || (climateStartup[i] & bit)) continue;
      const uint16_t sourceCluster = field ? 0x0405 : 0x0402;
      const bool standard = acceptsMeasurementSource(record,
          field ? MeasurementType::Humidity : MeasurementType::Temperature, 0, sourceCluster, 0);
      const uint8_t queryBit = standard ? bit << 2 : 16;
      if (climateStartup[i] & queryBit) continue;
      cluster = standard ? sourceCluster : ZigbeeTuya::kCluster;
      sentBit = queryBit;
      break;
    }
    if (!cluster) continue;
    uint16_t nwk = 0xFFFF;
    for (uint8_t j = 0; j < ZigbeeInterview::deviceCount(); ++j) {
      ZigbeeInterview::NetworkDevice device = {};
      if (ZigbeeInterview::getNetworkDevice(j, &device) &&
          memcmp(device.ieee, record.ieee, 8) == 0 &&
          device.state != ZigbeeInterview::NetworkState::Saved &&
          device.state != ZigbeeInterview::NetworkState::Left)
        nwk = device.nwk;
    }
    if (!nwk || nwk >= 0xFFF8 || !isReady() || !esp_zb_lock_acquire(0)) continue;
    static uint8_t sequence = 0;
    uint8_t read[] = {0x00, sequence++, 0x00, 0x00, 0x00};
    climateStartup[i] |= sentBit;
    const bool sent = cluster == ZigbeeTuya::kCluster
        ? ZigbeeTuya::sendQueryLocked(nwk, record.endpoint)
        : sendZclLocked(nwk, record.endpoint, cluster, read, sizeof(read));
    esp_zb_lock_release();
    SUPLA_LOG_INFO("Zigbee initial measurement Read: CH=%u NWK=0x%04X EP=%u cluster=0x%04X SDK=%s",
                   record.channel, nwk, record.endpoint, cluster, sent ? "accepted" : "failed");
    break;
  }

  for (uint8_t i = 0; i < recordCount; ++i) {
    if (!binarySensors[i]) continue;
    const auto &record = records[i];
    const bool readCoolkit = record.measurementType == MeasurementType::IasTamper;
    if (!readCoolkit && (binaryValueReceived[i] ||
        !supportsIasTamper(record, profiles, profileCount))) continue;
    const int related = findRecord(record.ieee, record.endpoint,
        readCoolkit ? MeasurementType::VirtualBinary : MeasurementType::IasTamper);
    const bool waitingForTamper = readCoolkit ||
        (related >= 0 && !binaryValueReceived[related]);
    portENTER_CRITICAL(&readingsLock);
    auto &initialRead = binaryInitialReads[i];
    const bool needRead = !readCoolkit ||
        (related >= 0 && !initialRead.coolkitUnsupported &&
         (!binaryValueReceived[i] || !latest[related].hasExternalTamper));
    const bool slowRetry = initialRead.attempts >= kBinaryInitialReadAttempts;
    const uint32_t interval = kBinaryInitialReadRetryMs *
        (slowRetry ? 15 : initialRead.apsPending ? 2 : 1);
    const bool ready = needRead && (!slowRetry || waitingForTamper) &&
        (!initialRead.sentAt || millis() - initialRead.sentAt >= interval);
    portEXIT_CRITICAL(&readingsLock);
    if (!ready) continue;
    uint16_t nwk = 0xFFFF;
    bool left = false;
    for (uint8_t j = 0; j < ZigbeeInterview::deviceCount(); ++j) {
      ZigbeeInterview::NetworkDevice device = {};
      if (ZigbeeInterview::getNetworkDevice(j, &device) &&
          memcmp(device.ieee, record.ieee, 8) == 0) {
        left = device.state == ZigbeeInterview::NetworkState::Left;
        if (device.state != ZigbeeInterview::NetworkState::Saved) nwk = device.nwk;
        break;
      }
    }
    if (left || !isReady() || !esp_zb_lock_acquire(0)) continue;
    if (!nwk || nwk >= 0xFFF8) {
      uint8_t ieee[8];
      memcpy(ieee, record.ieee, sizeof(ieee));
      nwk = esp_zb_address_short_by_ieee(ieee);
      if (!nwk || nwk >= 0xFFF8) {
        initialRead.sentAt = millis();
        esp_zb_lock_release();
        continue;
      }
    }
    static uint8_t sequence = 0;
    uint8_t read[] = {0x00, sequence++, 0x00, 0x02, 0x00};
    uint8_t tamperRead[] = {0x04, static_cast<uint8_t>(kCoolkitManufacturer),
                           static_cast<uint8_t>(kCoolkitManufacturer >> 8),
                           read[1], 0x00, static_cast<uint8_t>(kCoolkitTamperAttribute),
                           static_cast<uint8_t>(kCoolkitTamperAttribute >> 8)};
    portENTER_CRITICAL(&readingsLock);
    if (!slowRetry) ++initialRead.attempts;
    initialRead.sequence = read[1];
    initialRead.sentAt = millis();
    initialRead.apsPending = true;
    const uint8_t attempt = initialRead.attempts;
    portEXIT_CRITICAL(&readingsLock);
    const bool sent = readCoolkit
        ? sendZclLocked(nwk, record.endpoint, kCoolkitTamperCluster, tamperRead, sizeof(tamperRead))
        : sendZclLocked(nwk, record.endpoint, 0x0500, read, sizeof(read));
    if (!sent) {
      portENTER_CRITICAL(&readingsLock);
      initialRead.apsPending = false;
      portEXIT_CRITICAL(&readingsLock);
    }
    esp_zb_lock_release();
    SUPLA_LOG_INFO("Zigbee initial binary status Read: IEEE=%02X%02X%02X%02X%02X%02X%02X%02X NWK=0x%04X EP=%u cluster=0x%04X seq=%u attempt=%u/%u SDK=%s",
                   record.ieee[7], record.ieee[6], record.ieee[5], record.ieee[4],
                   record.ieee[3], record.ieee[2], record.ieee[1], record.ieee[0],
                    nwk, record.endpoint, readCoolkit ? kCoolkitTamperCluster : 0x0500,
                    read[1], attempt, kBinaryInitialReadAttempts,
                   sent ? "accepted" : "failed");
    break;
  }

  ZigbeeEvent zigbeeEvent = {};
  bool hasZigbeeEvent = false;
  uint16_t droppedEvents = 0;
  portENTER_CRITICAL(&eventLock);
  if (eventQueueCount) {
    zigbeeEvent = eventQueue[eventQueueHead];
    eventQueueHead = (eventQueueHead + 1) % kEventQueueSize;
    --eventQueueCount;
    hasZigbeeEvent = true;
  }
  droppedEvents = eventsDropped;
  eventsDropped = 0;
  portEXIT_CRITICAL(&eventLock);
  if (droppedEvents)
    SUPLA_LOG_WARNING("Zigbee local events dropped: %u", droppedEvents);
  if (hasZigbeeEvent) {
    const bool binaryEvent = zigbeeEvent.event == LocalEvent::BinaryActive ||
                             zigbeeEvent.event == LocalEvent::BinaryInactive;
    const int sourceRecord =
        !binaryEvent && zigbeeEvent.recordIndex < recordCount &&
                records[zigbeeEvent.recordIndex].measurementType ==
                    MeasurementType::ActionTrigger
            ? zigbeeEvent.recordIndex
            : findRecord(zigbeeEvent.ieee, zigbeeEvent.endpoint,
                         binaryEvent ? MeasurementType::VirtualBinary
                                     : MeasurementType::ActionTrigger);
    if (sourceRecord >= 0 &&
        records[sourceRecord].measurementType == MeasurementType::VirtualBinary &&
        (zigbeeEvent.event == LocalEvent::BinaryActive ||
         zigbeeEvent.event == LocalEvent::BinaryInactive))
      dispatchLocalEvent(sourceRecord, zigbeeEvent.event);
    else if (sourceRecord >= 0 && records[sourceRecord].measurementType ==
                                      MeasurementType::ActionTrigger &&
             zigbeeEvent.button.known && zigbeeEvent.button.value == 1 &&
             zigbeeEvent.event <= LocalEvent::Hold) {
      auto *trigger = buttonTriggers[sourceRecord];
      if (trigger) {
        dispatchLocalEvent(sourceRecord, zigbeeEvent.event);
        const int action = zigbeeEvent.event == LocalEvent::SinglePress
                               ? Supla::SEND_AT_SHORT_PRESS_x1
                           : zigbeeEvent.event == LocalEvent::DoublePress
                               ? Supla::SEND_AT_SHORT_PRESS_x2
                               : Supla::SEND_AT_HOLD;
        trigger->handleAction(0, action);
      }
    }
  }

  PendingReading reading = {};
  portENTER_CRITICAL(&readingsLock);
  for (uint8_t i = 0; i < kMaxSensors; ++i)
    if (pending[i].occupied) {
      reading = pending[i];
      pending[i] = {};
      break;
    }
  portEXIT_CRITICAL(&readingsLock);
  if (!reading.occupied) return;

  for (uint8_t index = 0; index < recordCount; ++index) {
    const auto &record = records[index];
    if (record.endpoint != reading.endpoint ||
        memcmp(record.ieee, reading.ieee, sizeof(record.ieee)) != 0)
      continue;
    Supla::Channel *channel = nullptr;
    if (record.measurementType == MeasurementType::VirtualBinary ||
        record.measurementType == MeasurementType::IasTamper) {
      const bool tamper = record.measurementType == MeasurementType::IasTamper;
      auto binarySensor = binarySensors[index];
      if (binarySensor) channel = binarySensor->getChannel();
      if (binarySensor && (tamper ? reading.hasIasStatus : reading.hasBinary)) {
        const bool active = tamper ? reading.tamper : reading.binary;
        if (tamper) {
          portENTER_CRITICAL(&readingsLock);
          latest[index].binary = active;
          latest[index].hasBinary = true;
          portEXIT_CRITICAL(&readingsLock);
        }
        const bool changed = !binaryValueReceived[index] || binarySensor->getValue() != active;
        if (active) binarySensor->set(); else binarySensor->clear();
        binaryValueReceived[index] = true;
        if (changed) Supla::Storage::ScheduleSave(5000);
        binarySensor->iterateAlways();
        channel->setStateOnline();
      }
    } else if (record.measurementType == MeasurementType::Kpop) {
      auto measurement = kpopSensors[index];
      if (measurement) channel = measurement->getChannel();
      if (measurement && reading.hasKpop) measurement->setValue(reading.kpop);
    } else if (record.measurementType == MeasurementType::Temperature) {
      auto sensor = thermometers[index];
      if (sensor) channel = sensor->getChannel();
      if (sensor && reading.hasTemperature) {
        sensor->setValue(reading.temperature);
        climateStartup[index] |= 1;
        channel->setNewValue(sensor->getValue());
        channel->setStateOnline();
      }
    } else if (record.measurementType == MeasurementType::Humidity) {
      auto sensor = hygrometers[index];
      if (sensor) channel = sensor->getChannel();
      if (sensor && reading.hasHumidity) {
        sensor->setValue(reading.humidity);
        climateStartup[index] |= 2;
        channel->setNewValue(sensor->getTemp(), sensor->getHumi());
        channel->setStateOnline();
      }
    } else if (record.measurementType == MeasurementType::TemperatureHumidity) {
      auto sensor = sensors[index];
      if (sensor) channel = sensor->getChannel();
      if (sensor) {
        if (reading.hasTemperature) {
          sensor->setTemp(reading.temperature);
          climateStartup[index] |= 1;
        }
        if (reading.hasHumidity) {
          sensor->setHumi(reading.humidity);
          climateStartup[index] |= 2;
        }
        if ((climateStartup[index] & 3) == 3) {
          channel->setNewValue(sensor->getTemp(), sensor->getHumi());
          channel->setStateOnline();
        }
      }
    }
    if (channel && reading.hasBattery) {
      channel->setBatteryPowered(true);
      channel->setBatteryLevel(reading.batteryLevel);
    }
  }
}

uint8_t deviceCount() { return recordCount; }

Supla::LocalAction *actionSource(uint8_t channel) {
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].channel == channel &&
        records[i].measurementType == MeasurementType::ActionTrigger &&
        channel >= BASE_BUTTON && channel < BASE_ROLLER_SHUTTER &&
        buttonTriggers[i])
      return &localActions[localActionSlots[i]];
  return nullptr;
}

uint8_t networkDeviceCount() {
  return ZigbeeInterview::deviceCount();
}

bool getNetworkDevice(uint8_t index, NetworkDevice *info) {
  return ZigbeeInterview::getNetworkDevice(index, info);
}

bool getDevice(uint8_t index, DeviceInfo *info) {
  if (!info) return false;
  portENTER_CRITICAL(&readingsLock);
  if (index >= recordCount) {
    portEXIT_CRITICAL(&readingsLock);
    return false;
  }
  memcpy(info->ieee, records[index].ieee, sizeof(info->ieee));
  info->endpoint = records[index].endpoint;
  info->channel = records[index].channel;
  info->measurementType = records[index].measurementType;
  info->temperature = latest[index].temperature;
  info->humidity = latest[index].humidity;
  info->hasTemperature = latest[index].hasTemperature;
  info->hasHumidity = latest[index].hasHumidity;
  info->binary = latest[index].binary;
  info->hasBinary = latest[index].hasBinary;
  info->kpop = latest[index].kpop;
  info->hasKpop = latest[index].hasKpop;
  info->batteryLevel = latest[index].batteryLevel;
  info->hasBattery = latest[index].hasBattery;
  const uint8_t profileId = records[index].profileId;
  info->temperatureSource = {};
  info->humiditySource = {};
  info->batteryDp = 0;
  info->binaryDp = 0;
  info->kpopSource = {};
  info->kpopCluster = 0;
  info->kpopAttribute = 0;
  info->kpopUnit = 0;
  info->binaryFunction = SUPLA_CHANNELFNC_BINARY_SENSOR;
  info->requiredSignature = 0;
  memcpy(info->localBindings, records[index].localBindings,
         sizeof(info->localBindings));
  if (profileId == kStandardProfile) {
    info->mappingOrigin = records[index].measurementType == MeasurementType::ActionTrigger &&
                                  (buttonSignatures[index][0].enabled ||
                                   buttonSignatures[index][1].enabled ||
                                   buttonSignatures[index][2].enabled)
                              ? MappingOrigin::UserProfile : MappingOrigin::StandardZcl;
  } else if (profileId < profileCount) {
    info->mappingOrigin = MappingOrigin::UserProfile;
    info->temperatureSource = profiles[profileId].temperature;
    info->humiditySource = profiles[profileId].humidity;
    info->batteryDp = profiles[profileId].batteryDp;
    info->binaryDp = profiles[profileId].binaryDp;
    info->binaryFunction = profiles[profileId].binaryFunction;
    info->kpopSource = profiles[profileId].kpop;
    info->kpopCluster = profiles[profileId].kpopCluster;
    info->kpopAttribute = profiles[profileId].kpopAttribute;
    info->kpopUnit = profiles[profileId].kpopUnit;
  } else {
    info->mappingOrigin = MappingOrigin::BuiltinDefinition;
    if (const auto *definition = ZigbeeDefinitions::byProfileId(profileId)) {
      info->temperatureSource = definition->temperature;
      info->humiditySource = definition->humidity;
      info->batteryDp = definition->batteryDp;
      info->binaryDp = definition->binaryDp;
      info->kpopSource = definition->kpop;
      info->kpopUnit = definition->kpopUnit;
      info->requiredSignature = definition->signature;
    }
  }
  if (records[index].measurementType == MeasurementType::Relay && relays[index]) {
    info->binary = relays[index]->isOn();
    info->hasBinary = relays[index]->getChannel()->isStateOnline();
  }
  info->meterValuesPresent = 0;
  if (auto *meter = electricityMeters[index]) {
    info->meterValuesPresent = meterReadings[index].received & 0x0F;
    if (!meterReadings[index].energyKwh) info->meterValuesPresent &= ~8;
    info->meterValues[0] = meter->getVoltage(0) / 100.0;
    info->meterValues[1] = meter->getCurrent(0) / 1000.0;
    info->meterValues[2] = meter->getPowerActive(0) / 100000.0;
    info->meterValues[3] = meter->getFwdActEnergy(0) / 100000.0;
  }
  portEXIT_CRITICAL(&readingsLock);
  return true;
}

bool getDiscoveredDevice(DiscoveredDevice *info) {
  if (!info) return false;
#ifdef SUPLA_ZIGBEE_GENERIC
  if (!discoveryPresent) {
    for (uint8_t i = recordCount; i > 0; --i) {
      const auto &record = records[i - 1];
      if (record.measurementType != MeasurementType::ActionTrigger ||
          record.profileId != kStandardProfile) continue;
      ZigbeeInterview::Info interview = {};
      if (!ZigbeeInterview::get(record.ieee, &interview)) continue;
      portENTER_CRITICAL(&readingsLock);
      if (!discoveryPresent) {
        discovered = {};
        memcpy(discovered.ieee, record.ieee, 8);
        discovered.endpoint = record.endpoint;
        memcpy(discovered.manufacturer, interview.manufacturer, sizeof(discovered.manufacturer));
        memcpy(discovered.model, interview.model, sizeof(discovered.model));
        discoveredShortAddress = interview.nwk;
        discovered.recognized = findStoredProfile(interview.manufacturer, interview.model) >= 0 ||
                                ZigbeeDefinitions::find(interview) != nullptr;
        discoveryPresent = true;
      }
      portEXIT_CRITICAL(&readingsLock);
      break;
    }
  }
#endif
  portENTER_CRITICAL(&readingsLock);
  const bool present = discoveryPresent;
  if (present) *info = discovered;
  portEXIT_CRITICAL(&readingsLock);
  if (present) {
    const int profileId = findStoredProfile(info->manufacturer, info->model);
    info->profileAddsTamper = profileId >= 0 && profiles[profileId].addTamper;
    info->addedToSupla = findRecord(info->ieee, info->endpoint) >= 0;
    if (info->addedToSupla) {
#ifdef SUPLA_ZIGBEE_GENERIC
      const auto &record = records[findRecord(info->ieee, info->endpoint)];
      if (record.measurementType != MeasurementType::ActionTrigger ||
          record.profileId != kStandardProfile)
#endif
        info->recognized = true;
    }
  }
  return present;
}

bool getLastCommand(LastCommand *command) {
  if (!command) return false;
  portENTER_CRITICAL(&readingsLock);
  const bool present = lastCommandPresent;
  if (present) *command = lastCommand;
  portEXIT_CRITICAL(&readingsLock);
  return present;
}

bool getDeviceLastCommand(const uint8_t ieee[8], LastCommand *command) {
  if (!ieee || !command) return false;
  portENTER_CRITICAL(&readingsLock);
  const bool present = deviceLastCommandPresent &&
                       memcmp(deviceLastCommand.ieee, ieee, 8) == 0;
  if (present) *command = deviceLastCommand;
  portEXIT_CRITICAL(&readingsLock);
  return present;
}

#ifdef SUPLA_ZIGBEE_GENERIC
bool getButtonEvidence(const uint8_t ieee[8], uint8_t endpoint, LastCommand *command) {
  if (!ieee || !command || !genericButtonDevice(ieee)) return false;
  bool found = false;
  portENTER_CRITICAL(&readingsLock);
  for (const auto &evidence : buttonEvidence)
    if (evidence.endpoint && (!endpoint || evidence.endpoint == endpoint) &&
        memcmp(evidence.ieee, ieee, 8) == 0) {
      *command = evidence;
      found = true;
      if (endpoint) break;
    }
  portEXIT_CRITICAL(&readingsLock);
  return found;
}

bool getButtonEvidenceAt(const uint8_t ieee[8], uint8_t index, LastCommand *command) {
  if (!ieee || !command || index >= 4 || !genericButtonDevice(ieee)) return false;
  portENTER_CRITICAL(&readingsLock);
  const bool found = buttonEvidence[index].endpoint &&
                     memcmp(buttonEvidence[index].ieee, ieee, 8) == 0;
  if (found) *command = buttonEvidence[index];
  portEXIT_CRITICAL(&readingsLock);
  return found;
}

bool beginButtonLearning(const uint8_t ieee[8], uint8_t action, uint8_t endpoint) {
  if (!ieee || action >= 3 || !genericButtonDevice(ieee)) return false;
  portENTER_CRITICAL(&readingsLock);
  buttonLearning = {};
  memcpy(buttonLearning.ieee, ieee, 8);
  buttonLearning.action = action;
  buttonLearning.endpoint = endpoint;
  buttonLearning.started = millis();
  memset(observedEvents, 0, sizeof(observedEvents));
  buttonLearning.active = true;
  portEXIT_CRITICAL(&readingsLock);
  const char *actions[] = {"Single", "Double", "Hold"};
  SUPLA_LOG_DEBUG("Learning started: IEEE=%02X%02X%02X%02X%02X%02X%02X%02X Action=%s",
                  ieee[7], ieee[6], ieee[5], ieee[4], ieee[3], ieee[2], ieee[1], ieee[0], actions[action]);
  return true;
}

void endButtonLearning() {
  portENTER_CRITICAL(&readingsLock);
  buttonLearning.active = false;
  portEXIT_CRITICAL(&readingsLock);
}

bool confirmButtonCandidate(uint32_t serial) {
  bool found = false;
  portENTER_CRITICAL(&readingsLock);
  if (buttonLearning.active && !buttonLearning.confirmed &&
      static_cast<uint32_t>(millis() - buttonLearning.started) < 30000) {
    for (const auto &event : observedEvents)
      if (event.count && event.fingerprint.serial == serial) found = true;
    if (found) {
      buttonLearning.selected = serial;
      buttonLearning.confirmed = true;
    }
  }
  const uint8_t action = buttonLearning.action;
  portEXIT_CRITICAL(&readingsLock);
  const char *actions[] = {"Single", "Double", "Hold"};
  if (found) SUPLA_LOG_DEBUG("Learning selection: Action=%s Fingerprint=%lu", actions[action], static_cast<unsigned long>(serial));
  return found;
}

bool getObservedEvent(const uint8_t ieee[8], uint8_t index, ObservedEvent *event) {
  if (!ieee || !event || index >= kObservedEvents) return false;
  portENTER_CRITICAL(&readingsLock);
  const bool found = observedEvents[index].count &&
                     memcmp(observedEvents[index].fingerprint.ieee, ieee, 8) == 0;
  if (found) *event = observedEvents[index];
  portEXIT_CRITICAL(&readingsLock);
  return found;
}

bool getLearningCommand(const uint8_t ieee[8], LastCommand *command,
                        uint32_t after, bool next) {
  if (!ieee || !command) return false;
  if (!genericButtonDevice(ieee)) return getLastCommand(command);
  bool found = false;
  portENTER_CRITICAL(&readingsLock);
  if (next) {
    if (buttonLearning.active && buttonLearning.confirmed &&
        memcmp(buttonLearning.ieee, ieee, 8) == 0) {
      for (const auto &event : observedEvents)
        if (event.count && event.fingerprint.serial == buttonLearning.selected) {
          *command = event.fingerprint;
          found = true;
        }
      buttonLearning.confirmed = false;
    }
    portEXIT_CRITICAL(&readingsLock);
    return found;
  }
  for (uint8_t i = 0; i < kObservedEvents; ++i)
    if (observedEvents[i].count &&
        memcmp(observedEvents[i].fingerprint.ieee, ieee, 8) == 0 &&
        (!next || observedEvents[i].fingerprint.serial > after) &&
        (!found || (next ? observedEvents[i].fingerprint.serial < command->serial
                        : observedEvents[i].fingerprint.serial > command->serial))) {
      *command = observedEvents[i].fingerprint;
      found = true;
    }
  portEXIT_CRITICAL(&readingsLock);
  return found;
}
#endif

bool getButtonSignatures(const uint8_t ieee[8], uint8_t endpoint,
                         uint8_t channel,
                         ButtonSignature signatures[3]) {
  if (!ieee || !signatures) return false;
  int index = -1;
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].endpoint == endpoint && records[i].channel == channel &&
        memcmp(records[i].ieee, ieee, 8) == 0) {
      index = i;
      break;
    }
  if (index < 0 || records[index].measurementType != MeasurementType::ActionTrigger ||
      records[index].profileId != kStandardProfile) return false;
  memcpy(signatures, buttonSignatures[index], sizeof(buttonSignatures[index]));
  return true;
}

bool validTuyaButtonMapping(const char *mapping, uint8_t buttonCount) {
  if (!mapping || buttonCount == 0 || buttonCount > kMaxTuyaPresetButtons ||
      strlen(mapping) != 3 * buttonCount) return false;
  for (uint8_t ep = 0; ep < buttonCount; ++ep) {
    uint8_t used = 0;
    for (uint8_t action = 0; action < 3; ++action) {
      const char gesture = mapping[ep * 3 + action];
      if (gesture == '-') continue;
      if (gesture < '0' || gesture > '2') return false;
      const uint8_t bit = 1 << (gesture - '0');
      if (used & bit) return false;
      used |= bit;
    }
    if (!used) return false;
  }
  return true;
}

size_t encodeButtonProfile(const ButtonProfile &profile, uint8_t *data, size_t size) {
  const size_t manufacturerSize = strlen(profile.manufacturer);
  const size_t modelSize = strlen(profile.model);
  if (!manufacturerSize || manufacturerSize > 32 || !modelSize || modelSize > 32 ||
      !profile.buttonCount || profile.buttonCount > kMaxActionTriggerButtons) return 0;
  ConfigBuffer output{data, size};
  const uint8_t header[] = {1, static_cast<uint8_t>(manufacturerSize),
                           static_cast<uint8_t>(modelSize), profile.buttonCount};
  if (!output.write(header, sizeof(header)) ||
      !output.write(reinterpret_cast<const uint8_t *>(profile.manufacturer), manufacturerSize) ||
      !output.write(reinterpret_cast<const uint8_t *>(profile.model), modelSize)) return 0;
  for (uint8_t button = 0; button < profile.buttonCount; ++button) {
    uint8_t endpoint = 0, mask = 0;
    const auto &signatures = profile.buttons[button].signatures;
    for (uint8_t action = 0; action < 3; ++action) {
      const auto &signature = signatures[action];
      if (!signature.enabled) continue;
      if (!signature.endpoint || signature.endpoint > 240 ||
          (endpoint && endpoint != signature.endpoint) ||
          signature.length > sizeof(signature.payload)) return 0;
      endpoint = signature.endpoint;
      mask |= 1 << action;
    }
    if (!mask || !output.write(endpoint) || !output.write(mask)) return 0;
    for (uint8_t action = 0; action < 3; ++action) {
      const auto &signature = signatures[action];
      if (!signature.enabled) continue;
      for (uint8_t previous = 0; previous <= button; ++previous) {
        const uint8_t limit = previous == button ? action : 3;
        for (uint8_t i = 0; i < limit; ++i) {
          const auto &other = profile.buttons[previous].signatures[i];
          if (other.enabled && other.endpoint == endpoint && other.cluster == signature.cluster &&
              other.command == signature.command && other.length == signature.length &&
              memcmp(other.payload, signature.payload, signature.length) == 0) return 0;
        }
      }
      const uint8_t fields[] = {static_cast<uint8_t>(signature.cluster),
                                static_cast<uint8_t>(signature.cluster >> 8),
                                signature.command, signature.length};
      if (!output.write(fields, sizeof(fields)) ||
          output.write(signature.payload, signature.length) != signature.length) return 0;
    }
  }
  return output.position;
}

bool decodeButtonProfile(uint8_t *data, size_t size, ButtonProfile *profile) {
  ConfigBuffer input{data, size};
  uint8_t header[4];
  if (!input.read(header, sizeof(header)) || header[0] != 1 ||
      !header[1] || header[1] > 32 || !header[2] || header[2] > 32 ||
      !header[3] || header[3] > kMaxActionTriggerButtons) return false;
  memset(profile, 0, sizeof(*profile));
  if (!input.read(reinterpret_cast<uint8_t *>(profile->manufacturer), header[1]) ||
      !input.read(reinterpret_cast<uint8_t *>(profile->model), header[2]) ||
      strlen(profile->manufacturer) != header[1] || strlen(profile->model) != header[2])
    return false;
  profile->buttonCount = header[3];
  for (uint8_t button = 0; button < profile->buttonCount; ++button) {
    uint8_t row[2];
    if (!input.read(row, sizeof(row)) || !row[1] || row[1] > 7) return false;
    for (uint8_t action = 0; action < 3; ++action) {
      if (!(row[1] & (1 << action))) continue;
      uint8_t fields[4];
      auto &signature = profile->buttons[button].signatures[action];
      if (!input.read(fields, sizeof(fields)) || fields[3] > sizeof(signature.payload) ||
          input.read(signature.payload, fields[3]) != fields[3]) return false;
      signature.endpoint = row[0];
      signature.cluster = fields[0] | (static_cast<uint16_t>(fields[1]) << 8);
      signature.command = fields[2];
      signature.length = fields[3];
      signature.enabled = true;
    }
  }
  // Reuse the encoder's validation without allocating a second buffer.
  return !input.available() && encodeButtonProfile(*profile, data, size) == size;
}

constexpr char kPortableProfilesKey[] = "zbPortable";
constexpr uint8_t kPortableVersion = 1;
constexpr uint8_t kPortableButton = 'B', kPortableRelay = 'R', kPortableSensor = 'S';
constexpr uint8_t kMaxStoredButtonProfiles = 128;

bool captureButtonProfile(const uint8_t ieee[8], ButtonProfile *profile) {
  ZigbeeInterview::Info interview = {};
  if (!ZigbeeInterview::get(ieee, &interview) ||
      !interview.manufacturer[0] || !interview.model[0]) return false;
  memset(profile, 0, sizeof(*profile));
  memcpy(profile->manufacturer, interview.manufacturer, sizeof(profile->manufacturer));
  memcpy(profile->model, interview.model, sizeof(profile->model));
  for (uint8_t i = 0; i < recordCount && profile->buttonCount < kMaxActionTriggerButtons; ++i) {
    if (records[i].measurementType != MeasurementType::ActionTrigger ||
        records[i].profileId != kStandardProfile || memcmp(records[i].ieee, ieee, 8) != 0)
      continue;
    bool learned = false;
    for (const auto &signature : buttonSignatures[i]) learned |= signature.enabled;
    if (learned) memcpy(profile->buttons[profile->buttonCount++].signatures, buttonSignatures[i],
                        sizeof(buttonSignatures[i]));
  }
  // Compare devices independently of the order their endpoints were configured.
  const auto endpointOf = [](const ButtonConfiguration &button) {
    for (const auto &signature : button.signatures)
      if (signature.enabled) return signature.endpoint;
    return uint8_t{0};
  };
  for (uint8_t i = 1; i < profile->buttonCount; ++i) {
    const ButtonConfiguration button = profile->buttons[i];
    uint8_t position = i;
    for (; position && endpointOf(profile->buttons[position - 1]) > endpointOf(button); --position)
      profile->buttons[position] = profile->buttons[position - 1];
    profile->buttons[position] = button;
  }
  return profile->buttonCount != 0;
}

bool suggestButtonProfile(const DiscoveredDevice &device, ButtonProfile *profile) {
  if (!device.manufacturer[0] || !device.model[0]) return false;
  bool found = false;
  std::unique_ptr<ButtonProfile> candidate;
  std::unique_ptr<uint8_t[]> encoded;
  size_t matchingSize = 0;
  for (uint8_t i = 0; i < recordCount; ++i) {
    const auto &record = records[i];
    if (record.measurementType != MeasurementType::ActionTrigger ||
        record.profileId != kStandardProfile || memcmp(record.ieee, device.ieee, 8) == 0)
      continue;
    bool visited = false;
    for (uint8_t j = 0; j < i; ++j)
      if (records[j].measurementType == MeasurementType::ActionTrigger &&
          records[j].profileId == kStandardProfile &&
          memcmp(records[j].ieee, record.ieee, 8) == 0) visited = true;
    if (visited) continue;
    ZigbeeInterview::Info interview = {};
    if (!ZigbeeInterview::get(record.ieee, &interview) ||
        strcmp(interview.manufacturer, device.manufacturer) != 0 ||
        strcmp(interview.model, device.model) != 0) continue;
    if (!found) {
      found = captureButtonProfile(record.ieee, profile);
      continue;
    }
    if (!candidate) {
      candidate.reset(new (std::nothrow) ButtonProfile);
      encoded.reset(new (std::nothrow) uint8_t[2 * kMaxButtonProfileBytes]);
      if (!candidate || !encoded) return false;
      matchingSize = encodeButtonProfile(*profile, encoded.get(), kMaxButtonProfileBytes);
      if (!matchingSize) return false;
    }
    if (!captureButtonProfile(record.ieee, candidate.get())) continue;
    uint8_t *comparison = encoded.get() + kMaxButtonProfileBytes;
    if (encodeButtonProfile(*candidate, comparison, kMaxButtonProfileBytes) != matchingSize ||
        memcmp(encoded.get(), comparison, matchingSize) != 0) return false;
  }
  return found;
}

bool configureButtons(const uint8_t ieee[8], uint8_t endpoint,
                      const ButtonConfiguration buttons[],
                      uint8_t buttonCount) {
  if (!ieee || !endpoint || !buttons || !isReady() ||
      !buttonCount || buttonCount > kMaxActionTriggerButtons) {
    SUPLA_LOG_WARNING("Zigbee button mapping rejected: invalid input or coordinator state");
    return false;
  }
  const int existingButton = findRecord(ieee, endpoint);
#ifdef SUPLA_ZIGBEE_GENERIC
  const bool updatingButton = existingButton >= 0 && buttonCount == 1 &&
      records[existingButton].measurementType == MeasurementType::ActionTrigger &&
      records[existingButton].profileId == kStandardProfile && genericButtonDevice(ieee);
  LastCommand evidence = {};
  const bool emptyButton = buttonCount == 1 &&
      (updatingButton || getButtonEvidence(ieee, endpoint, &evidence));
  if (existingButton >= 0 && buttonCount == 1 && !updatingButton) {
#else
  if (existingButton >= 0) {
#endif
    SUPLA_LOG_WARNING("Zigbee button mapping rejected: device already configured");
    return false;
  }
  ZigbeeInterview::Info device = {};
  if (!ZigbeeInterview::get(ieee, &device) || !device.manufacturer[0] ||
      !device.model[0]) {
    SUPLA_LOG_WARNING("Zigbee button mapping rejected: incomplete interview");
    return false;
  }
  if (ZigbeeDefinitions::find(device)) {
    SUPLA_LOG_WARNING("Zigbee button mapping rejected: built-in profile");
    return false;
  }
  uint8_t selectedButtons[kMaxActionTriggerButtons] = {};
  uint8_t configuredButtonCount = 0;
  for (uint8_t button = 0; button < buttonCount; ++button) {
    bool configured = false;
    for (uint8_t action = 0; action < 3; ++action)
      configured |= buttons[button].signatures[action].enabled;
    if (configured) selectedButtons[configuredButtonCount++] = button;
  }
#ifdef SUPLA_ZIGBEE_GENERIC
  if (!configuredButtonCount && emptyButton) {
    selectedButtons[configuredButtonCount++] = 0;
  }
#endif
  if (!configuredButtonCount) {
    SUPLA_LOG_WARNING("Zigbee button mapping rejected: no configured buttons or free records");
    return false;
  }
  for (uint8_t button = 0; button < buttonCount; ++button) {
    uint8_t buttonEndpoint = 0;
    for (uint8_t action = 0; action < 3; ++action) {
      const auto &signature = buttons[button].signatures[action];
      if (!signature.enabled) continue;
#ifdef SUPLA_ZIGBEE_GENERIC
      if (updatingButton && signature.endpoint != endpoint) return false;
#endif
      if (!signature.endpoint || (buttonEndpoint && buttonEndpoint != signature.endpoint)) {
        SUPLA_LOG_WARNING("Zigbee button mapping rejected: inconsistent endpoint");
        return false;
      }
      buttonEndpoint = signature.endpoint;
      if (signature.length > sizeof(signature.payload)) {
        SUPLA_LOG_WARNING("Zigbee button mapping rejected: signature payload too long");
        return false;
      }
      for (uint8_t otherButton = 0; otherButton <= button; ++otherButton) {
        const uint8_t actionLimit = otherButton == button ? action : 3;
        for (uint8_t otherAction = 0; otherAction < actionLimit;
             ++otherAction) {
          const auto &other = buttons[otherButton].signatures[otherAction];
          if (other.enabled && other.endpoint == signature.endpoint &&
              other.cluster == signature.cluster &&
              other.command == signature.command &&
              other.length == signature.length &&
              memcmp(other.payload, signature.payload, signature.length) == 0) {
            SUPLA_LOG_WARNING("Zigbee button mapping rejected: duplicate signature");
            return false;
          }
        }
      }
    }
  }
#ifdef SUPLA_ZIGBEE_GENERIC
  if (updatingButton) {
    ButtonSignature previous[3] = {};
    memcpy(previous, buttonSignatures[existingButton], sizeof(previous));
    memcpy(buttonSignatures[existingButton], buttons[0].signatures, sizeof(previous));
    if (!saveConfig()) {
      memcpy(buttonSignatures[existingButton], previous, sizeof(previous));
      return false;
    }
    restartPending = true;
    return true;
  }
#endif
  uint8_t addedButtons[kMaxActionTriggerButtons] = {};
  uint8_t additions = 0;
#ifdef SUPLA_ZIGBEE_GENERIC
  bool claimedRecords[kMaxSensors] = {};
  uint8_t updateRecords[kMaxActionTriggerButtons] = {};
  uint8_t updateButtons[kMaxActionTriggerButtons] = {};
  uint8_t updates = 0;
#endif
  for (uint8_t button = 0; button < configuredButtonCount; ++button) {
    const uint8_t selected = selectedButtons[button];
#ifdef SUPLA_ZIGBEE_GENERIC
    uint8_t target = endpoint;
    for (const auto &signature : buttons[selected].signatures) {
      if (!signature.enabled) continue;
      target = signature.endpoint;
      break;
    }
    int existing = -1;
    for (uint8_t i = 0; i < recordCount; ++i) {
      if (records[i].endpoint != target || memcmp(records[i].ieee, ieee, 8) != 0)
        continue;
      if (records[i].measurementType != MeasurementType::ActionTrigger ||
          records[i].profileId != kStandardProfile) return false;
      if (!claimedRecords[i] && existing < 0) existing = i;
    }
    if (existing >= 0) {
      claimedRecords[existing] = true;
      if (memcmp(buttonSignatures[existing], buttons[selected].signatures,
                 sizeof(buttonSignatures[existing])) != 0) {
        updateRecords[updates] = existing;
        updateButtons[updates++] = selected;
      }
      continue;
    }
#endif
    addedButtons[additions++] = selected;
  }
  if (recordCount + additions > kMaxSensors) return false;
  uint8_t channels[kMaxActionTriggerButtons] = {};
  for (uint8_t button = 0; button < additions; ++button) {
    const uint8_t first = freeChannel(MeasurementType::ActionTrigger);
    if (first == 0xFF) {
      SUPLA_LOG_WARNING("Zigbee button mapping rejected: no free channel");
      return false;
    }
    uint8_t channel = first;
    for (; channel < BASE_ROLLER_SHUTTER; ++channel) {
      bool selected = channelUsed(channel) || recordUsesChannel(channel);
      for (uint8_t previous = 0; previous < button; ++previous)
        selected |= channels[previous] == channel;
      if (!selected) break;
    }
    if (channel >= BASE_ROLLER_SHUTTER) {
      SUPLA_LOG_WARNING("Zigbee button mapping rejected: no free channel range");
      return false;
    }
    channels[button] = channel;
  }
#ifdef SUPLA_ZIGBEE_GENERIC
  if (!additions && !updates) return true;
  auto *previous = updates ? new (std::nothrow) ButtonConfiguration[updates] : nullptr;
  if (updates && !previous) return false;
  for (uint8_t i = 0; i < updates; ++i) {
    auto &signatures = buttonSignatures[updateRecords[i]];
    memcpy(previous[i].signatures, signatures, sizeof(signatures));
    memcpy(signatures, buttons[updateButtons[i]].signatures, sizeof(signatures));
  }
#endif
  const uint8_t firstIndex = recordCount;
  for (uint8_t button = 0; button < additions; ++button) {
    const uint8_t index = recordCount;
    SensorRecord &record = records[index];
    record = {};
    latest[index] = {};
    memcpy(record.ieee, ieee, sizeof(record.ieee));
#ifdef SUPLA_ZIGBEE_GENERIC
    record.endpoint = endpoint;
#endif
    const auto &configuration = buttons[addedButtons[button]];
    for (uint8_t action = 0; action < 3; ++action)
      if (configuration.signatures[action].enabled)
        record.endpoint = configuration.signatures[action].endpoint;
    record.channel = channels[button];
    record.profileId = kStandardProfile;
    record.measurementType = MeasurementType::ActionTrigger;
    memcpy(buttonSignatures[index], configuration.signatures,
           sizeof(buttonSignatures[index]));
    ++recordCount;
  }
  if (!saveConfig()) {
    SUPLA_LOG_WARNING("Zigbee button mapping rejected: configuration save failed");
    recordCount = firstIndex;
    for (uint8_t index = firstIndex;
         index < firstIndex + additions; ++index) {
      records[index] = {};
      memset(buttonSignatures[index], 0, sizeof(buttonSignatures[index]));
    }
#ifdef SUPLA_ZIGBEE_GENERIC
    for (uint8_t i = 0; i < updates; ++i)
      memcpy(buttonSignatures[updateRecords[i]], previous[i].signatures,
             sizeof(previous[i].signatures));
    delete[] previous;
#endif
    return false;
  }
#ifdef SUPLA_ZIGBEE_GENERIC
  delete[] previous;
#endif
  restartPending = true;
  return true;
}

bool addDiscovered(const uint8_t ieee[8], uint8_t endpoint,
                   MeasurementType selectedType, bool tamper) {
  if (!ieee || !endpoint || !isReady() || recordCount >= kMaxSensors ||
      findRecord(ieee, endpoint) >= 0)
    return false;
  ZigbeeInterview::Info device = {};
  if (!ZigbeeInterview::get(ieee, &device)) return false;
  const int storedProfile = findStoredProfile(device.manufacturer, device.model);
  const auto *definition = ZigbeeDefinitions::find(device);
  uint8_t profileId = kStandardProfile;
  MeasurementType type = MeasurementType::TemperatureHumidity;
  if (storedProfile >= 0 &&
      selectedType == MeasurementType::TemperatureHumidity) {
    profileId = storedProfile;
    type = profiles[profileId].measurementType;
    tamper = tamper || profiles[profileId].addTamper;
  } else if (definition &&
             selectedType == MeasurementType::TemperatureHumidity) {
    profileId = ZigbeeDefinitions::profileId(*definition);
    type = definition->measurementType;
  } else {
    uint8_t confirmed = 0;
    for (uint8_t i = 0; i < device.capabilityCount; ++i)
      if (device.capabilities[i].endpoint == endpoint)
        confirmed = device.capabilities[i].confirmed;
    const bool hasTemperature = confirmed & ZigbeeCapabilities::Temperature;
    const bool hasHumidity = confirmed & ZigbeeCapabilities::Humidity;
    if (!hasTemperature && !hasHumidity) return false;
    if (selectedType == MeasurementType::Temperature && !hasTemperature)
      return false;
    if (selectedType == MeasurementType::Humidity && !hasHumidity)
      return false;
    if (selectedType == MeasurementType::Temperature ||
        selectedType == MeasurementType::Humidity)
      type = selectedType;
    else if (!hasHumidity) type = MeasurementType::Temperature;
    else if (!hasTemperature) type = MeasurementType::Humidity;
  }
  const uint8_t channel = freeChannel(type);
  if (channel == 0xFF) return false;
  Source kpop = {};
  bool hasKpop = false;
  if (profileId < profileCount) {
    kpop = profiles[profileId].kpop;
    hasKpop = kpop.dp || profiles[profileId].kpopCluster;
  } else if (definition) {
    kpop = definition->kpop;
    hasKpop = kpop.dp;
  }
  const bool separateKpop = type != MeasurementType::Kpop && hasKpop;
  if (tamper && (type != MeasurementType::VirtualBinary ||
                 (profileId < profileCount ? profiles[profileId].binaryDp :
                  definition ? definition->binaryDp : 0) != kIasZoneSource)) return false;
  if (recordCount + 1 + separateKpop + tamper > kMaxSensors)
    return false;
  const uint8_t kpopChannel = separateKpop
      ? freeChannel(MeasurementType::Kpop, channel) : 0xFF;
  if (separateKpop && kpopChannel == 0xFF) return false;
  const uint8_t tamperChannel = tamper
      ? freeChannel(MeasurementType::IasTamper, channel, kpopChannel) : 0xFF;
  if (tamper && (tamperChannel == 0xFF || tamperChannel == channel || tamperChannel == kpopChannel))
    return false;
  portENTER_CRITICAL(&readingsLock);
  SensorRecord &record = records[recordCount];
  record = {};
  latest[recordCount] = {};
  memcpy(record.ieee, ieee, sizeof(record.ieee));
  record.endpoint = endpoint;
  record.channel = channel;
  record.profileId = profileId;
  record.measurementType = type;
  ++recordCount;
  if (tamper) {
    auto &extra = records[recordCount];
    extra = record;
    extra.channel = tamperChannel;
    extra.measurementType = MeasurementType::IasTamper;
    latest[recordCount++] = {};
  }
  if (separateKpop) {
    SensorRecord &kpopRecord = records[recordCount];
    kpopRecord = {};
    latest[recordCount] = {};
    memcpy(kpopRecord.ieee, ieee, sizeof(kpopRecord.ieee));
    kpopRecord.endpoint = endpoint;
    kpopRecord.channel = kpopChannel;
    kpopRecord.profileId = profileId;
    kpopRecord.measurementType = MeasurementType::Kpop;
    ++recordCount;
  }
  portEXIT_CRITICAL(&readingsLock);
  if (!saveConfig()) {
    portENTER_CRITICAL(&readingsLock);
    recordCount -= 1 + separateKpop + tamper;
    portEXIT_CRITICAL(&readingsLock);
    return false;
  }
  restartPending = true;
  commitConfigBeforeRestart();
  return true;
}

bool setLocalBindings(const uint8_t ieee[8], uint8_t endpoint, uint8_t button,
                      const LocalBinding bindings[3]) {
  if (!ieee || !bindings) return false;
  const int index = button == 0
      ? findRecord(ieee, endpoint, MeasurementType::VirtualBinary)
      : button == 1
          ? findRecord(ieee, endpoint, MeasurementType::ActionTrigger) : -1;
  if (index < 0) return false;
  const bool buttonSource =
      records[index].measurementType == MeasurementType::ActionTrigger;
  const bool binarySource =
      records[index].measurementType == MeasurementType::VirtualBinary;
  if ((!buttonSource || button != 1) && (!binarySource || button != 0))
    return false;
  if (binarySource && bindings[2].command != LocalCommand::None) return false;
  for (uint8_t i = 0; i < 3; ++i) {
    if (bindings[i].command > LocalCommand::Toggle) return false;
    if (bindings[i].command != LocalCommand::None &&
        (bindings[i].targetChannel == records[index].channel ||
         !cm.getLocalActionTarget(bindings[i].targetChannel)))
      return false;
  }
  LocalBinding previous[3] = {};
  memcpy(previous, records[index].localBindings, sizeof(previous));
  memcpy(records[index].localBindings, bindings, sizeof(previous));
  if (!saveConfig()) {
    memcpy(records[index].localBindings, previous, sizeof(previous));
    return false;
  }
  restartPending = true;
  commitConfigBeforeRestart();
  return true;
}

RelayMeterPreset importedRelayMeter(const char *manufacturer, const char *model, uint8_t endpoint);

RelayMeterPreset suggestRelayMeter(const uint8_t ieee[8], uint8_t endpoint) {
  if (findRecord(ieee, endpoint, MeasurementType::Relay) >= 0)
    return RelayMeterPreset::Default;
  ZigbeeInterview::Info target = {};
  if (!ZigbeeInterview::get(ieee, &target) || !target.manufacturer[0] || !target.model[0])
    return RelayMeterPreset::Default;

  RelayMeterPreset suggestion = RelayMeterPreset::Default;
  for (uint8_t i = 0; i < recordCount; ++i) {
    const auto &record = records[i];
    if (record.measurementType != MeasurementType::Relay || record.endpoint != endpoint ||
        memcmp(record.ieee, ieee, 8) == 0) continue;
    ZigbeeInterview::Info saved = {};
    if (!ZigbeeInterview::get(record.ieee, &saved) ||
        strcmp(target.manufacturer, saved.manufacturer) != 0 ||
        strcmp(target.model, saved.model) != 0) continue;
    const auto preset = findRecord(record.ieee, endpoint, MeasurementType::ElectricityMeter) >= 0
                            ? RelayMeterPreset::Enabled : RelayMeterPreset::Disabled;
    if (suggestion != RelayMeterPreset::Default && suggestion != preset)
      return RelayMeterPreset::Conflict;
    suggestion = preset;
  }
  return suggestion == RelayMeterPreset::Default
             ? importedRelayMeter(target.manufacturer, target.model, endpoint) : suggestion;
}

struct PortableItem {
  uint8_t tag;
  uint8_t *data;
  size_t size;
};

ConfigBuffer builtinPortableProfiles();

bool nextPortableItem(ConfigBuffer &input, PortableItem &item) {
  uint8_t header[3];
  if (!input.read(header, sizeof(header))) return false;
  item.tag = header[0];
  item.size = header[1] | (static_cast<size_t>(header[2]) << 8);
  if (!item.size || item.size > input.size - input.position) return false;
  item.data = input.data + input.position;
  input.position += item.size;
  return true;
}

bool appendPortableItem(ConfigBuffer &output, uint8_t tag, const uint8_t *data, size_t size) {
  ConfigBuffer existing{output.data, output.position, 1};
  PortableItem item = {};
  while (nextPortableItem(existing, item))
    if (item.tag == tag && item.size == size && memcmp(item.data, data, size) == 0) return true;
  const uint8_t header[] = {tag, static_cast<uint8_t>(size), static_cast<uint8_t>(size >> 8)};
  return output.write(header, sizeof(header)) && output.write(data, size) == size;
}

std::unique_ptr<uint8_t[]> readPortableProfiles(size_t &size, bool editable = false) {
  size = 0;
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return {};
  const int stored = cfg->getBlobSize(kPortableProfilesKey);
  if (stored > static_cast<int>(kMaxPortableProfileBytes)) return {};
  const size_t capacity = editable ? kMaxPortableProfileBytes : stored > 0 ? stored : 0;
  if (!capacity) return {};
  std::unique_ptr<uint8_t[]> result(new (std::nothrow) uint8_t[capacity]);
  if (!result) return {};
  if (stored <= 0) {
    result[0] = kPortableVersion;
    size = 1;
  } else {
    if (!cfg->getBlob(kPortableProfilesKey, reinterpret_cast<char *>(result.get()), stored) ||
        result[0] != kPortableVersion) return {};
    size = stored;
  }
  return result;
}

bool writePortableProfiles(const uint8_t *data, size_t size) {
  auto *cfg = Supla::Storage::ConfigInstance();
  if (!cfg || !cfg->setBlob(kPortableProfilesKey, reinterpret_cast<const char *>(data), size) ||
      cfg->getBlobSize(kPortableProfilesKey) != static_cast<int>(size)) return false;
  cfg->saveWithDelay(5000);
  return true;
}

bool portableCatalogFits(ConfigBuffer input) {
  input.size = input.position;
  input.position = 1;
  uint8_t buttons = 0;
  while (input.available()) {
    PortableItem item = {};
    if (!nextPortableItem(input, item) ||
        (item.tag == kPortableButton && ++buttons > kMaxStoredButtonProfiles)) return false;
  }
  return true;
}

bool sameButtonProfileModel(const PortableItem &a, const PortableItem &b) {
  if (a.tag != kPortableButton || b.tag != kPortableButton || a.size < 4 || b.size < 4 ||
      memcmp(a.data, b.data, 3) != 0) return false;
  const size_t length = a.data[1] + a.data[2];
  return a.size >= 4 + length && b.size >= 4 + length &&
         memcmp(a.data + 4, b.data + 4, length) == 0;
}

bool hasButtonProfileModel(ConfigBuffer catalog, const PortableItem &profile) {
  PortableItem item = {};
  while (nextPortableItem(catalog, item))
    if (sameButtonProfileModel(item, profile)) return true;
  return false;
}

bool getButtonProfile(uint8_t index, ButtonProfile *profile) {
  size_t size;
  auto data = readPortableProfiles(size);
  const ConfigBuffer local{data.get(), size, data ? 1u : 0u};
  auto input = local;
  PortableItem item = {};
  while (nextPortableItem(input, item)) {
    if (item.tag != kPortableButton) continue;
    if (index == 0) return decodeButtonProfile(item.data, item.size, profile);
    --index;
  }
  auto builtins = builtinPortableProfiles();
  while (nextPortableItem(builtins, item)) {
    if (item.tag != kPortableButton || hasButtonProfileModel(local, item)) continue;
    if (index == 0) return decodeButtonProfile(item.data, item.size, profile);
    --index;
  }
  return false;
}

bool saveButtonProfile(const ButtonProfile &profile) {
  size_t size;
  auto catalog = readPortableProfiles(size, true);
  std::unique_ptr<uint8_t[]> encoded(new (std::nothrow) uint8_t[kMaxButtonProfileBytes]);
  if (!catalog || !encoded) return false;
  const size_t length = encodeButtonProfile(profile, encoded.get(), kMaxButtonProfileBytes);
  if (!length) return false;
  const PortableItem replacement{kPortableButton, encoded.get(), length};
  ConfigBuffer input{catalog.get(), size, 1};
  size_t end = 1;
  while (input.available()) {
    const size_t start = input.position;
    PortableItem item = {};
    if (!nextPortableItem(input, item)) return false;
    if (sameButtonProfileModel(item, replacement)) continue;
    const size_t bytes = input.position - start;
    if (end != start) memmove(catalog.get() + end, catalog.get() + start, bytes);
    end += bytes;
  }
  ConfigBuffer output{catalog.get(), kMaxPortableProfileBytes, end};
  return appendPortableItem(output, kPortableButton, encoded.get(), length) &&
         portableCatalogFits(output) && writePortableProfiles(output.data, output.position);
}

bool readPortableIdentity(ConfigBuffer &item, Profile &profile) {
  uint8_t sizes[2];
  return item.read(sizes, sizeof(sizes)) &&
         sizes[0] > 0 && sizes[0] <= 32 && sizes[1] > 0 && sizes[1] <= 32 &&
         item.read(reinterpret_cast<uint8_t *>(profile.manufacturer), sizes[0]) == sizes[0] &&
         item.read(reinterpret_cast<uint8_t *>(profile.model), sizes[1]) == sizes[1] &&
         strlen(profile.manufacturer) == sizes[0] && strlen(profile.model) == sizes[1];
}

bool writePortableIdentity(ConfigBuffer &item, const char *manufacturer, const char *model) {
  const uint8_t sizes[] = {static_cast<uint8_t>(strlen(manufacturer)),
                           static_cast<uint8_t>(strlen(model))};
  return sizes[0] && sizes[1] && sizes[0] <= 32 && sizes[1] <= 32 &&
         item.write(sizes, sizeof(sizes)) &&
         item.write(reinterpret_cast<const uint8_t *>(manufacturer), sizes[0]) == sizes[0] &&
         item.write(reinterpret_cast<const uint8_t *>(model), sizes[1]) == sizes[1];
}

bool readPortableSensor(const PortableItem &record, Profile &profile) {
  ConfigBuffer item{record.data, record.size};
  uint8_t f[16];
  if (!readPortableIdentity(item, profile) || !item.read(f, sizeof(f)))
    return false;
  profile.addTamper = 0;
  if (item.available() &&
      (item.read(&profile.addTamper, 1) != 1 || profile.addTamper != 1 ||
       f[6] != kIasZoneSource || item.available()))
    return false;
  profile.measurementType = static_cast<MeasurementType>(f[0]);
  profile.temperature = {f[1], f[2]};
  profile.humidity = {f[3], f[4]};
  profile.batteryDp = f[5];
  profile.binaryDp = f[6];
  profile.binaryFunction = f[7] | (static_cast<uint16_t>(f[8]) << 8);
  profile.kpop = {f[9], f[10]};
  profile.kpopCluster = f[11] | (static_cast<uint16_t>(f[12]) << 8);
  profile.kpopAttribute = f[13] | (static_cast<uint16_t>(f[14]) << 8);
  profile.kpopUnit = f[15];
  const auto type = profile.measurementType;
  if (type < MeasurementType::Temperature || type > MeasurementType::Kpop ||
      type == MeasurementType::ActionTrigger || profile.kpopUnit > 3) return false;
  const auto validSource = [](Source source) {
    return source.divisor == 1 || source.divisor == 10 || source.divisor == 100;
  };
  if ((profile.temperature.dp && !validSource(profile.temperature)) ||
      (profile.humidity.dp && !validSource(profile.humidity)) ||
      ((profile.kpop.dp || profile.kpopCluster) && !validSource(profile.kpop)) ||
      (profile.kpop.dp && profile.kpopCluster) ||
      ((type == MeasurementType::VirtualBinary) != (profile.binaryDp != 0)) ||
      (type == MeasurementType::Kpop && !profile.kpop.dp && !profile.kpopCluster))
    return false;
  if (type == MeasurementType::VirtualBinary) {
    Supla::BinarySensorChannel channel;
    if (!channel.isFunctionValid(profile.binaryFunction)) return false;
  }
  switch (profile.kpopCluster) {
    case 0x0001: case 0x0006: case 0x0406: case 0x0500: case 0x0702: case 0x0B04:
      return false;
    case 0x0400:
      return profile.kpopAttribute != 0 && profile.kpopUnit == 1;
    default:
      return !profile.kpop.dp ||
             (profile.kpop.dp != profile.temperature.dp && profile.kpop.dp != profile.humidity.dp &&
              profile.kpop.dp != profile.batteryDp && profile.kpop.dp != profile.binaryDp);
  }
}

bool decodePortableRelay(const PortableItem &record, Profile &identity, uint8_t &endpoint,
                         RelayMeterPreset &preset) {
  ConfigBuffer item{record.data, record.size};
  uint8_t f[2];
  if (!readPortableIdentity(item, identity) || !item.read(f, sizeof(f)) || item.available() ||
      !f[0] || f[0] > 240 || f[1] < static_cast<uint8_t>(RelayMeterPreset::Disabled) ||
      f[1] > static_cast<uint8_t>(RelayMeterPreset::Conflict)) return false;
  endpoint = f[0];
  preset = static_cast<RelayMeterPreset>(f[1]);
  return true;
}

RelayMeterPreset relayMeterFromCatalog(ConfigBuffer input, const char *manufacturer,
                                       const char *model, uint8_t endpoint) {
  PortableItem item = {};
  RelayMeterPreset result = RelayMeterPreset::Default;
  while (nextPortableItem(input, item)) {
    Profile identity = {};
    uint8_t savedEndpoint = 0;
    RelayMeterPreset preset = RelayMeterPreset::Default;
    if (item.tag == kPortableRelay && decodePortableRelay(item, identity, savedEndpoint, preset) &&
        savedEndpoint == endpoint && strcmp(identity.manufacturer, manufacturer) == 0 &&
        strcmp(identity.model, model) == 0) {
      if (result != RelayMeterPreset::Default && result != preset)
        return RelayMeterPreset::Conflict;
      result = preset;
    }
  }
  return result;
}

RelayMeterPreset importedRelayMeter(const char *manufacturer, const char *model, uint8_t endpoint) {
  size_t size;
  auto data = readPortableProfiles(size);
  const auto local = data ? relayMeterFromCatalog({data.get(), size, 1}, manufacturer, model, endpoint)
                          : RelayMeterPreset::Default;
  return local == RelayMeterPreset::Default
             ? relayMeterFromCatalog(builtinPortableProfiles(), manufacturer, model, endpoint) : local;
}

void loadSensorProfilesFromCatalog(ConfigBuffer input, ConfigBuffer local = {}) {
  const auto catalog = input;
  PortableItem item = {};
  while (profileCount < kMaxSensors && nextPortableItem(input, item)) {
    Profile profile = {};
    if (item.tag != kPortableSensor || !readPortableSensor(item, profile) ||
        findStoredProfile(profile.manufacturer, profile.model) >= 0 ||
        ZigbeeDefinitions::suggestedMapping(profile.manufacturer, profile.model)) continue;
    auto remaining = catalog;
    PortableItem other = {};
    bool conflicting = false;
    while (nextPortableItem(remaining, other)) {
      Profile candidate = {};
      if (other.tag == kPortableSensor && readPortableSensor(other, candidate) &&
          strcmp(profile.manufacturer, candidate.manufacturer) == 0 &&
          strcmp(profile.model, candidate.model) == 0 &&
          (item.size != other.size || memcmp(item.data, other.data, item.size) != 0)) {
        conflicting = true;
        break;
      }
    }
    auto overrides = local;
    while (!conflicting && nextPortableItem(overrides, other)) {
      Profile candidate = {};
      conflicting = other.tag == kPortableSensor && readPortableSensor(other, candidate) &&
          strcmp(profile.manufacturer, candidate.manufacturer) == 0 &&
          strcmp(profile.model, candidate.model) == 0;
    }
    if (!conflicting) profiles[profileCount++] = profile;
  }
}

void loadPortableSensorProfiles() {
  size_t size;
  auto data = readPortableProfiles(size);
  const ConfigBuffer local{data.get(), size, data ? 1u : 0u};
  loadSensorProfilesFromCatalog(local);
  loadSensorProfilesFromCatalog(builtinPortableProfiles(), local);
}

bool validatePortableProfiles(uint8_t *data, size_t size) {
  if (size <= 1 || size > kMaxPortableProfileBytes || data[0] != kPortableVersion) return false;
  std::unique_ptr<ButtonProfile> button;
  uint8_t buttons = 0;
  ConfigBuffer input{data, size, 1};
  while (input.available()) {
    PortableItem item = {};
    Profile profile = {};
    uint8_t endpoint;
    RelayMeterPreset preset;
    if (!nextPortableItem(input, item)) return false;
    if (item.tag == kPortableButton) {
      if (!button) button.reset(new (std::nothrow) ButtonProfile);
      if (!button || ++buttons > kMaxStoredButtonProfiles ||
          !decodeButtonProfile(item.data, item.size, button.get())) return false;
    } else if (item.tag == kPortableRelay) {
      if (!decodePortableRelay(item, profile, endpoint, preset)) return false;
    } else if (item.tag == kPortableSensor) {
      if (!readPortableSensor(item, profile)) return false;
    } else {
      return false;
    }
  }
  return true;
}

bool importPortableProfiles(uint8_t *data, size_t size) {
  if (!validatePortableProfiles(data, size)) return false;
  size_t stored;
  auto catalog = readPortableProfiles(stored, true);
  if (!catalog) return false;
  ConfigBuffer output{catalog.get(), kMaxPortableProfileBytes, stored};
  ConfigBuffer input{data, size, 1};
  PortableItem item = {};
  while (nextPortableItem(input, item))
    if (!appendPortableItem(output, item.tag, item.data, item.size)) return false;
  return portableCatalogFits(output) && writePortableProfiles(output.data, output.position);
}

const char *portableProfileType(MeasurementType type) {
  switch (type) {
    case MeasurementType::Temperature: return "temperature";
    case MeasurementType::TemperatureHumidity: return "temperatureHumidity";
    case MeasurementType::Humidity: return "humidity";
    case MeasurementType::VirtualBinary: return "binary";
    case MeasurementType::ActionTrigger: return "buttons";
    case MeasurementType::Kpop: return "measurement";
    case MeasurementType::Relay: return "relay";
    default: return "";
  }
}

bool appendPortableSensor(ConfigBuffer &output, const Profile &profile) {
  uint8_t data[2 + 64 + 16 + 1];
  ConfigBuffer item{data, sizeof(data)};
  const auto &p = profile;
  const uint8_t fields[] = {static_cast<uint8_t>(p.measurementType), p.temperature.dp,
      p.temperature.divisor, p.humidity.dp, p.humidity.divisor, p.batteryDp, p.binaryDp,
      static_cast<uint8_t>(p.binaryFunction), static_cast<uint8_t>(p.binaryFunction >> 8),
      p.kpop.dp, p.kpop.divisor, static_cast<uint8_t>(p.kpopCluster),
      static_cast<uint8_t>(p.kpopCluster >> 8), static_cast<uint8_t>(p.kpopAttribute),
      static_cast<uint8_t>(p.kpopAttribute >> 8), p.kpopUnit};
  return writePortableIdentity(item, p.manufacturer, p.model) &&
         item.write(fields, sizeof(fields)) == sizeof(fields) &&
         (!p.addTamper || item.write(1) == 1) &&
         appendPortableItem(output, kPortableSensor, item.data, item.position);
}

bool readJsonNumber(const cJSON *object, const char *key, uint16_t &number,
                    uint16_t maximum, bool required = false) {
  const cJSON *value = cJSON_GetObjectItemCaseSensitive(object, key);
  if (!value) return !required;
  if (!cJSON_IsNumber(value) || value->valuedouble < 0 ||
      value->valuedouble > maximum || value->valuedouble != value->valueint) return false;
  number = value->valueint;
  return true;
}

template <typename Value>
bool readJsonField(const cJSON *object, const char *key, Value &field,
                   uint16_t maximum, bool required = false) {
  uint16_t value = field;
  if (!readJsonNumber(object, key, value, maximum, required)) return false;
  field = static_cast<Value>(value);
  return true;
}

bool readJsonIdentity(const cJSON *object, const char *key, char result[33]) {
  const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(object, key));
  if (!value || !value[0] || strlen(value) > 32) return false;
  memcpy(result, value, strlen(value) + 1);
  return true;
}

bool readJsonSignature(const cJSON *item, ButtonSignature &signature) {
  const char *payload = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(item, "payload"));
  if (!payload || strlen(payload) % 2 || strlen(payload) > 2 * sizeof(signature.payload) ||
      !readJsonField(item, "cluster", signature.cluster, 65535, true) ||
      !readJsonField(item, "command", signature.command, 255, true)) return false;
  const auto digit = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
  };
  signature.length = strlen(payload) / 2;
  for (uint8_t i = 0; i < signature.length; ++i) {
    const int high = digit(payload[2 * i]), low = digit(payload[2 * i + 1]);
    if (high < 0 || low < 0) return false;
    signature.payload[i] = (high << 4) | low;
  }
  signature.enabled = true;
  return true;
}

bool encodeJsonButtonProfile(const cJSON *entry, ConfigBuffer &output) {
  std::unique_ptr<ButtonProfile> button(new (std::nothrow) ButtonProfile{});
  std::unique_ptr<uint8_t[]> encoded(new (std::nothrow) uint8_t[kMaxButtonProfileBytes]);
  const cJSON *rows = cJSON_GetObjectItemCaseSensitive(entry, "buttons");
  if (!button || !encoded || !cJSON_IsArray(rows) ||
      !readJsonIdentity(entry, "manufacturer", button->manufacturer) ||
      !readJsonIdentity(entry, "model", button->model)) return false;
  const char *gestures[] = {"click", "doubleClick", "hold"};
  const cJSON *row = nullptr;
  cJSON_ArrayForEach(row, rows) {
    uint8_t endpoint = 0;
    if (button->buttonCount == kMaxActionTriggerButtons ||
        !readJsonField(row, "endpoint", endpoint, 240, true) || !endpoint) return false;
    for (uint8_t i = 0; i < 3; ++i) {
      const cJSON *item = cJSON_GetObjectItemCaseSensitive(row, gestures[i]);
      if (!item) continue;
      auto &signature = button->buttons[button->buttonCount].signatures[i];
      signature.endpoint = endpoint;
      if (!readJsonSignature(item, signature)) return false;
    }
    ++button->buttonCount;
  }
  const size_t size = encodeButtonProfile(*button, encoded.get(), kMaxButtonProfileBytes);
  return size && appendPortableItem(output, kPortableButton, encoded.get(), size);
}

bool encodePortableProfilesJson(const char *json, size_t length, ConfigBuffer &output) {
  if (!json || !length || length > kMaxPortableProfileJsonBytes) return false;
  if (length >= 3 && memcmp(json, "\xEF\xBB\xBF", 3) == 0) {
    json += 3;
    length -= 3;
  }
  const char *end = nullptr;
  std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(
      cJSON_ParseWithLengthOpts(json, length, &end, false), cJSON_Delete);
  if (!root || !end) return false;
  for (; end < json + length; ++end)
    if (*end != ' ' && *end != '\r' && *end != '\n' && *end != '\t') return false;
  uint16_t version = 0;
  const cJSON *entries = cJSON_GetObjectItemCaseSensitive(root.get(), "profiles");
  if (!readJsonNumber(root.get(), "version", version, kPortableVersion, true) ||
      version != kPortableVersion || !cJSON_IsArray(entries)) return false;
  if (!output.write(kPortableVersion)) return false;
  const cJSON *entry = nullptr;
  cJSON_ArrayForEach(entry, entries) {
    const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "type"));
    if (!name) return false;
    MeasurementType type = {};
    for (uint8_t i = 1; i <= static_cast<uint8_t>(MeasurementType::Relay); ++i)
      if (strcmp(name, portableProfileType(static_cast<MeasurementType>(i))) == 0)
        type = static_cast<MeasurementType>(i);
    if (type == MeasurementType::ActionTrigger) {
      if (!encodeJsonButtonProfile(entry, output)) return false;
      continue;
    }
    Profile p = {};
    p.measurementType = type;
    if (!readJsonIdentity(entry, "manufacturer", p.manufacturer) ||
        !readJsonIdentity(entry, "model", p.model)) return false;
    if (type == MeasurementType::Relay) {
      uint8_t endpoint = 0;
      const cJSON *meter = cJSON_GetObjectItemCaseSensitive(entry, "energyMeter");
      if (!readJsonField(entry, "endpoint", endpoint, 240, true) || !endpoint ||
          (!cJSON_IsBool(meter) && !cJSON_IsNull(meter))) return false;
      const auto preset = cJSON_IsTrue(meter) ? RelayMeterPreset::Enabled :
                          cJSON_IsFalse(meter) ? RelayMeterPreset::Disabled : RelayMeterPreset::Conflict;
      uint8_t record[2 + 64 + 2];
      ConfigBuffer item{record, sizeof(record)};
      if (!writePortableIdentity(item, p.manufacturer, p.model) ||
          !item.write(endpoint) || !item.write(static_cast<uint8_t>(preset)) ||
          !appendPortableItem(output, kPortableRelay, item.data, item.position)) return false;
    } else if (type == MeasurementType{} ||
               !readJsonField(entry, "temperatureDp", p.temperature.dp, 255) ||
               !readJsonField(entry, "temperatureDivisor", p.temperature.divisor, 100) ||
               !readJsonField(entry, "humidityDp", p.humidity.dp, 255) ||
               !readJsonField(entry, "humidityDivisor", p.humidity.divisor, 100) ||
               !readJsonField(entry, "batteryDp", p.batteryDp, 255) ||
               !readJsonField(entry, "binaryDp", p.binaryDp, 255) ||
               !readJsonField(entry, "binaryFunction", p.binaryFunction, 65535) ||
               !readJsonField(entry, "addTamper", p.addTamper, 1) ||
               (p.addTamper && (type != MeasurementType::VirtualBinary ||
                                p.binaryDp != kIasZoneSource)) ||
               !readJsonField(entry, "measurementDp", p.kpop.dp, 255) ||
               !readJsonField(entry, "measurementDivisor", p.kpop.divisor, 100) ||
               !readJsonField(entry, "measurementCluster", p.kpopCluster, 65535) ||
               !readJsonField(entry, "measurementAttribute", p.kpopAttribute, 65535) ||
               !readJsonField(entry, "measurementUnit", p.kpopUnit, 3) ||
               !appendPortableSensor(output, p)) return false;
  }
  return true;
}

bool importPortableProfilesJson(const char *json) {
  if (!json) return false;
  std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[kMaxPortableProfileBytes]);
  if (!data) return false;
  ConfigBuffer output{data.get(), kMaxPortableProfileBytes};
  return encodePortableProfilesJson(json, strlen(json), output) &&
         importPortableProfiles(output.data, output.position);
}

ConfigBuffer builtinPortableProfiles() {
  static uint8_t data[sizeof(kBuiltinZigbeeProfiles)];
  static const size_t size = [] {
    ConfigBuffer output{data, sizeof(data)};
    return encodePortableProfilesJson(kBuiltinZigbeeProfiles, sizeof(kBuiltinZigbeeProfiles) - 1, output)
               ? output.position : size_t{0};
  }();
  return {data, size, size ? 1u : 0u};
}

bool hasPortableRecordMapping(const SensorRecord &record) {
  return record.measurementType == MeasurementType::Relay ||
         (record.profileId == kStandardProfile &&
          (record.measurementType == MeasurementType::Temperature ||
           record.measurementType == MeasurementType::Humidity ||
           record.measurementType == MeasurementType::TemperatureHumidity));
}

bool appendPortableRecord(ConfigBuffer &output, const SensorRecord &record) {
  if (!hasPortableRecordMapping(record)) return true;
  ZigbeeInterview::Info identity = {};
  if (!ZigbeeInterview::get(record.ieee, &identity) ||
      !identity.manufacturer[0] || !identity.model[0]) return true;
  if (record.measurementType != MeasurementType::Relay) {
    if (ZigbeeDefinitions::suggestedMapping(identity.manufacturer, identity.model)) return true;
    Profile standard = {};
    memcpy(standard.manufacturer, identity.manufacturer, sizeof(standard.manufacturer));
    memcpy(standard.model, identity.model, sizeof(standard.model));
    standard.measurementType = record.measurementType;
    return appendPortableSensor(output, standard);
  }
  uint8_t data[2 + 64 + 2];
  ConfigBuffer item{data, sizeof(data)};
  const auto meter = findRecord(record.ieee, record.endpoint, MeasurementType::ElectricityMeter) >= 0
                         ? RelayMeterPreset::Enabled : RelayMeterPreset::Disabled;
  return writePortableIdentity(item, identity.manufacturer, identity.model) &&
         item.write(record.endpoint) && item.write(static_cast<uint8_t>(meter)) &&
         appendPortableItem(output, kPortableRelay, item.data, item.position);
}

bool containsButtonMapping(const ButtonProfile &saved, const ButtonProfile &candidate) {
  if (strcmp(saved.manufacturer, candidate.manufacturer) != 0 ||
      strcmp(saved.model, candidate.model) != 0) return false;
  for (uint8_t row = 0; row < candidate.buttonCount; ++row) {
    bool found = false;
    for (uint8_t i = 0; i < saved.buttonCount && !found; ++i) {
      found = true;
      for (uint8_t action = 0; action < 3 && found; ++action) {
        const auto &want = candidate.buttons[row].signatures[action];
        const auto &have = saved.buttons[i].signatures[action];
        if (want.enabled)
          found = have.enabled && want.endpoint == have.endpoint &&
                  want.cluster == have.cluster && want.command == have.command &&
                  want.length == have.length && memcmp(want.payload, have.payload, want.length) == 0;
      }
    }
    if (!found) return false;
  }
  return true;
}

bool appendCapturedButtons(ConfigBuffer &output, const uint8_t ieee[8]) {
  std::unique_ptr<ButtonProfile> profile(new (std::nothrow) ButtonProfile);
  if (!profile) return false;
  if (!captureButtonProfile(ieee, profile.get())) return true;
  std::unique_ptr<ButtonProfile> saved(new (std::nothrow) ButtonProfile);
  if (!saved) return false;
  ConfigBuffer input{output.data, output.position, 1};
  PortableItem item = {};
  while (nextPortableItem(input, item))
    if (item.tag == kPortableButton && decodeButtonProfile(item.data, item.size, saved.get()) &&
        containsButtonMapping(*saved, *profile)) return true;
  std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[kMaxButtonProfileBytes]);
  if (!data) return false;
  const size_t size = encodeButtonProfile(*profile, data.get(), kMaxButtonProfileBytes);
  return size && appendPortableItem(output, kPortableButton, data.get(), size);
}

size_t exportPortableProfiles(uint8_t *data, size_t capacity) {
  ConfigBuffer output{data, capacity};
  if (!output.write(kPortableVersion)) return 0;
  size_t importedSize;
  auto imported = readPortableProfiles(importedSize);
  if (imported) {
    ConfigBuffer input{imported.get(), importedSize, 1};
    PortableItem item = {};
    while (nextPortableItem(input, item)) {
      if (item.tag == kPortableSensor) {
        Profile profile = {};
        if (readPortableSensor(item, profile) &&
            findStoredProfile(profile.manufacturer, profile.model) >= 0)
          continue;
      }
      if ((item.tag == kPortableButton || item.tag == kPortableRelay || item.tag == kPortableSensor) &&
          !appendPortableItem(output, item.tag, item.data, item.size)) return 0;
    }
  }
  for (uint8_t i = 0; i < profileCount; ++i)
    if (!appendPortableSensor(output, profiles[i])) return 0;
  for (uint8_t i = 0; i < recordCount; ++i) {
    const auto &record = records[i];
    if (record.measurementType == MeasurementType::ActionTrigger && record.profileId == kStandardProfile) {
      bool first = true;
      for (uint8_t j = 0; j < i; ++j)
        if (records[j].measurementType == MeasurementType::ActionTrigger &&
            records[j].profileId == kStandardProfile && memcmp(records[j].ieee, record.ieee, 8) == 0)
          first = false;
      if (first && !appendCapturedButtons(output, record.ieee)) return 0;
    }
    if (!appendPortableRecord(output, record)) return 0;
  }
  return portableCatalogFits(output) ? output.position : 0;
}

size_t previewPortableProfiles(uint8_t *data, size_t capacity) {
  const size_t size = exportPortableProfiles(data, capacity);
  if (!size) return 0;
  const ConfigBuffer local{data, size, 1};
  ConfigBuffer output{data, capacity, size};
  auto builtins = builtinPortableProfiles();
  PortableItem item = {};
  while (nextPortableItem(builtins, item)) {
    if (item.tag == kPortableButton) {
      if (hasButtonProfileModel(local, item)) continue;
    } else if (item.tag == kPortableRelay) {
      Profile identity = {};
      uint8_t endpoint = 0;
      RelayMeterPreset preset = RelayMeterPreset::Default;
      if (!decodePortableRelay(item, identity, endpoint, preset) ||
          relayMeterFromCatalog(local, identity.manufacturer, identity.model, endpoint) !=
              RelayMeterPreset::Default) continue;
    } else {
      continue;
    }
    if (!appendPortableItem(output, item.tag, item.data, item.size)) return 0;
  }
  return output.position;
}

bool visitPortableProfiles(uint8_t *data, size_t size,
                           void (*visit)(const PortableProfileView &, void *), void *context) {
  if (!data || !visit || !size || size > kMaxPortableProfileBytes || data[0] != kPortableVersion)
    return false;
  ConfigBuffer input{data, size, 1};
  std::unique_ptr<ButtonProfile> buttons;
  while (input.available()) {
    PortableItem item = {};
    PortableProfileView view = {};
    Profile profile = {};
    if (!nextPortableItem(input, item)) return false;
    if (item.tag == kPortableButton) {
      if (!buttons) buttons.reset(new (std::nothrow) ButtonProfile);
      if (!buttons || !decodeButtonProfile(item.data, item.size, buttons.get())) return false;
      view.manufacturer = buttons->manufacturer;
      view.model = buttons->model;
      view.type = MeasurementType::ActionTrigger;
      view.buttons = buttons.get();
    } else {
      if (item.tag == kPortableRelay) {
        if (!decodePortableRelay(item, profile, view.endpoint, view.meter)) return false;
        view.type = MeasurementType::Relay;
      } else if (item.tag == kPortableSensor) {
        if (!readPortableSensor(item, profile)) return false;
        view.type = profile.measurementType;
        view.temperature = profile.temperature;
        view.humidity = profile.humidity;
        view.kpop = profile.kpop;
        view.kpopCluster = profile.kpopCluster;
        view.kpopAttribute = profile.kpopAttribute;
        view.batteryDp = profile.batteryDp;
        view.binaryDp = profile.binaryDp;
        view.binaryFunction = profile.binaryFunction;
        view.addTamper = profile.addTamper;
        view.kpopUnit = profile.kpopUnit;
      } else {
        return false;
      }
      view.manufacturer = profile.manufacturer;
      view.model = profile.model;
    }
    visit(view, context);
  }
  return true;
}

bool retainRemovedProfiles(const uint8_t ieee[8], bool endpointOnly) {
  bool hasMapping = false;
  for (uint8_t i = 0; i < recordCount && !hasMapping; ++i) {
    const auto &record = records[i];
    if (memcmp(record.ieee, ieee, 8) != 0) continue;
    if (!endpointOnly) {
      hasMapping = hasPortableRecordMapping(record);
    } else if (record.measurementType == MeasurementType::ActionTrigger &&
               record.profileId == kStandardProfile) {
      for (const auto &signature : buttonSignatures[i]) hasMapping |= signature.enabled;
    }
  }
  if (!hasMapping) return true;
  size_t size;
  auto data = readPortableProfiles(size, true);
  if (!data) return false;
  ConfigBuffer output{data.get(), kMaxPortableProfileBytes, size};
  if (endpointOnly) {
    if (!appendCapturedButtons(output, ieee)) return false;
  } else {
    for (uint8_t i = 0; i < recordCount; ++i)
      if (memcmp(records[i].ieee, ieee, 8) == 0 && !appendPortableRecord(output, records[i]))
        return false;
  }
  return output.position == size ||
         (portableCatalogFits(output) && writePortableProfiles(output.data, output.position));
}

bool configureRelay(const uint8_t ieee[8], uint8_t endpoint, bool addMeter) {
  if (!ieee || !endpoint || !isReady()) return false;
  ZigbeeInterview::Info interview = {};
  if (!ZigbeeInterview::get(ieee, &interview)) return false;
  bool supported = false, metering = false, level = false, color = false;
  for (uint8_t i = 0; interview.hasDetails && i < interview.endpointCount; ++i)
    if (interview.endpoints[i].id == endpoint && interview.endpoints[i].profileId == 0x0104)
      for (uint8_t j = 0; j < interview.endpoints[i].inputCount; ++j) {
        supported |= interview.endpoints[i].input[j] == 0x0006;
        metering |= interview.endpoints[i].input[j] == 0x0702 || interview.endpoints[i].input[j] == 0x0B04;
        level |= interview.endpoints[i].input[j] == 0x0008;
        color |= interview.endpoints[i].input[j] == 0x0300;
      }
  if (!supported || (level && color) || (addMeter && !metering)) return false;
  const bool newRelay = findRecord(ieee, endpoint, MeasurementType::Relay) < 0;
  const bool newMeter = addMeter && findRecord(ieee, endpoint, MeasurementType::ElectricityMeter) < 0;
  if (recordCount + newRelay + newMeter > kMaxSensors) return false;
  const uint8_t relayChannel = newRelay ? freeChannel(MeasurementType::Relay) : 0;
  const uint8_t meterChannel = newMeter ? freeChannel(MeasurementType::ElectricityMeter) : 0;
  if (relayChannel == 0xFF || meterChannel == 0xFF ||
      (newRelay && newMeter && relayChannel == meterChannel)) return false;
  if (!newRelay && !newMeter) return true;
  const uint8_t previousCount = recordCount;
  for (uint8_t i = 0; i < 2; ++i) {
    if (i ? !newMeter : !newRelay) continue;
    auto &record = records[recordCount];
    record = {};
    latest[recordCount] = {};
    memcpy(record.ieee, ieee, 8);
    record.endpoint = endpoint;
    record.channel = i ? meterChannel : relayChannel;
    record.profileId = kStandardProfile;
    record.measurementType = i ? MeasurementType::ElectricityMeter : MeasurementType::Relay;
    ++recordCount;
  }
  if (!saveConfig()) {
    for (uint8_t i = previousCount; i < recordCount; ++i) records[i] = {};
    recordCount = previousCount;
    return false;
  }
  restartPending = true;
  return true;
}

bool configureLighting(const uint8_t ieee[8], uint8_t endpoint) {
  if (!ieee || !endpoint || !isReady() || recordCount >= kMaxSensors || findRecord(ieee, endpoint) >= 0) return false;
  ZigbeeInterview::Info info = {};
  if (!ZigbeeInterview::get(ieee, &info)) return false;
  uint8_t clusters = 0;
  for (uint8_t i = 0; info.hasDetails && i < info.endpointCount; ++i)
    if (info.endpoints[i].id == endpoint && info.endpoints[i].profileId == 0x0104)
      for (uint8_t j = 0; j < info.endpoints[i].inputCount; ++j) {
        const uint16_t cluster = info.endpoints[i].input[j];
        if (cluster == 0x0006) clusters |= 1;
        if (cluster == 0x0008) clusters |= 2;
        if (cluster == 0x0300) clusters |= 4;
      }
  if (clusters != 7) return false;
  const uint8_t channel = freeChannel(MeasurementType::Lighting);
  if (channel == 0xFF) return false;
  auto &record = records[recordCount];
  record = {};
  latest[recordCount] = {};
  memcpy(record.ieee, ieee, 8);
  record.endpoint = endpoint;
  record.channel = channel;
  record.profileId = kStandardProfile;
  record.measurementType = MeasurementType::Lighting;
  ++recordCount;
  if (!saveConfig()) { --recordCount; record = {}; return false; }
  restartPending = true;
  return true;
}

bool configureDiscovered(MeasurementType type, Source temperature,
                         Source humidity, uint8_t batteryDp,
                         uint8_t binaryDp, Source kpop,
                         uint16_t kpopCluster, uint16_t kpopAttribute,
                         uint8_t kpopUnit, uint16_t binaryFunction, bool tamper) {
  if (!isReady() || recordCount >= kMaxSensors ||
      type < MeasurementType::Temperature || type > MeasurementType::Kpop) {
    SUPLA_LOG_WARNING("Zigbee profile rejected: ready=%u records=%u/%u type=%u",
                      isReady(), recordCount, kMaxSensors, static_cast<unsigned>(type));
    return false;
  }
  DiscoveredDevice device = {};
  if (!getDiscoveredDevice(&device) || !device.manufacturer[0] ||
      !device.model[0] || device.addedToSupla) {
    SUPLA_LOG_WARNING("Zigbee profile rejected: device identity unavailable or device already added (%s / %s)",
                      device.manufacturer, device.model);
    return false;
  }
  const int existingProfile = findStoredProfile(device.manufacturer, device.model);
  if (existingProfile < 0 && profileCount >= kMaxSensors) return false;
  if (existingProfile >= 0)
    for (uint8_t i = 0; i < recordCount; ++i)
      if (records[i].profileId == existingProfile) return false;
  if (type != MeasurementType::Temperature &&
      type != MeasurementType::TemperatureHumidity) temperature = {};
  if (type != MeasurementType::Humidity &&
      type != MeasurementType::TemperatureHumidity) humidity = {};
  if (!temperature.dp) temperature = {};
  if (!humidity.dp) humidity = {};
  if (!kpop.dp && !kpopCluster) kpop = {};
  if (kpopUnit > 3) return false;
  if (kpopCluster == 0x0400 && kpopUnit != 1) return false;
  if (type != MeasurementType::VirtualBinary && binaryDp) return false;
  if (type == MeasurementType::VirtualBinary) {
    Supla::BinarySensorChannel binaryChannel;
    if (!binaryChannel.isFunctionValid(binaryFunction)) return false;
  }
  if ((kpop.dp && kpopCluster) || (!kpopCluster && kpopAttribute)) return false;
  if (temperature.dp && humidity.dp && temperature.dp == humidity.dp) return false;
  if (batteryDp && (batteryDp == temperature.dp || batteryDp == humidity.dp ||
                    batteryDp == binaryDp || batteryDp == kpop.dp))
    return false;
  if (type == MeasurementType::VirtualBinary) {
    bool validBinary = false;
    if (binaryDp && binaryDp != 0xFF && binaryDp != kIasZoneSource)
      for (uint8_t i = 0; i < device.valueCount; ++i) {
        const auto &value = device.values[i];
        if (value.dp == binaryDp && value.datatype == 0x04 &&
            value.value >= 0 && value.value <= 1)
          validBinary = true;
      }
    else if (binaryDp == 0xFF || binaryDp == kIasZoneSource)
      for (uint8_t i = 0; i < device.zclValueCount; ++i)
        if (binaryDp == 0xFF ? device.zclValues[i].cluster == 0x0406 &&
                                   device.zclValues[i].attribute == 0
                             : device.zclValues[i].cluster == 0x0500 &&
                                   device.zclValues[i].attribute == 0x0002)
          validBinary = true;
    if (!validBinary) return false;
  }
  if (type == MeasurementType::Kpop && !kpop.dp && !kpopCluster) return false;
  if (kpop.dp) {
    if (kpop.dp == temperature.dp || kpop.dp == humidity.dp ||
        kpop.dp == binaryDp ||
        (kpop.divisor != 1 && kpop.divisor != 10 &&
         kpop.divisor != 100)) return false;
    bool validKpop = false;
    for (uint8_t i = 0; i < device.valueCount; ++i)
      if (device.values[i].dp == kpop.dp && device.values[i].datatype == 0x02)
        validKpop = true;
    if (!validKpop) return false;
  }
  if (kpopCluster) {
    if (kpopCluster == 0x0001 || kpopCluster == 0x0006 ||
        (kpopCluster == 0x0400 && kpopAttribute != 0) ||
        kpopCluster == 0x0406 || kpopCluster == 0x0500 ||
        kpopCluster == 0x0702 || kpopCluster == 0x0B04 ||
        (kpop.divisor != 1 && kpop.divisor != 10 &&
         kpop.divisor != 100)) return false;
    bool validKpop = false;
    for (uint8_t i = 0; i < device.zclValueCount; ++i)
      if (device.zclValues[i].cluster == kpopCluster &&
          device.zclValues[i].attribute == kpopAttribute)
        validKpop = true;
    if (!validKpop) return false;
  }
  if (batteryDp) {
    bool validBattery = false;
    for (uint8_t i = 0; i < device.valueCount; ++i)
      if (device.values[i].dp == batteryDp &&
          device.values[i].datatype == 0x02 &&
          device.values[i].value >= 0 && device.values[i].value <= 100)
        validBattery = true;
    if (!validBattery) return false;
  }
  ZigbeeInterview::Info interview = {};
  ZigbeeInterview::get(device.ieee, &interview);
  uint8_t confirmed = 0;
  for (uint8_t i = 0; i < interview.capabilityCount; ++i)
    if (interview.capabilities[i].endpoint == device.endpoint)
      confirmed |= interview.capabilities[i].confirmed;
  auto sourceValid = [&device, confirmed](Source source, bool required,
                                         bool isTemperature) {
    if (!required) return source.dp == 0 && source.divisor == 0;
    if (!source.dp)
      return source.divisor == 0 &&
             (confirmed & (isTemperature ? ZigbeeCapabilities::Temperature
                                         : ZigbeeCapabilities::Humidity));
    if (source.divisor != 1 && source.divisor != 10 &&
        source.divisor != 100) return false;
    for (uint8_t i = 0; i < device.valueCount; ++i)
      if (device.values[i].dp == source.dp) {
        const float value = static_cast<float>(device.values[i].value) /
                            source.divisor;
        return isTemperature ? (value >= -100 && value <= 100)
                             : (value >= 0 && value <= 100);
      }
    return false;
  };
  if (!sourceValid(temperature, type == MeasurementType::Temperature ||
                                    type == MeasurementType::TemperatureHumidity, true) ||
      !sourceValid(humidity, type == MeasurementType::Humidity ||
                                 type == MeasurementType::TemperatureHumidity, false)) {
    SUPLA_LOG_WARNING("Zigbee profile rejected: temperature DP=%u divisor=%u humidity DP=%u divisor=%u confirmed=0x%02X values=%u",
                      temperature.dp, temperature.divisor, humidity.dp, humidity.divisor,
                      confirmed, device.valueCount);
    return false;
  }
  const uint8_t channel = freeChannel(type);
  if (channel == 0xFF) {
    SUPLA_LOG_WARNING("Zigbee profile rejected: no free SUPLA channel for type=%u",
                      static_cast<unsigned>(type));
    return false;
  }
  const bool separateKpop = type != MeasurementType::Kpop &&
                            (kpop.dp || kpopCluster);
  if (tamper && (type != MeasurementType::VirtualBinary || binaryDp != kIasZoneSource))
    return false;
  if (recordCount + 1 + separateKpop + tamper > kMaxSensors)
    return false;
  const uint8_t kpopChannel = separateKpop
      ? freeChannel(MeasurementType::Kpop, channel) : 0xFF;
  if (separateKpop && kpopChannel == 0xFF) return false;
  const uint8_t tamperChannel = tamper
      ? freeChannel(MeasurementType::IasTamper, channel, kpopChannel) : 0xFF;
  if (tamper && (tamperChannel == 0xFF || tamperChannel == channel || tamperChannel == kpopChannel))
    return false;
  const uint8_t profileId = existingProfile >= 0 ? existingProfile : profileCount;
  const Profile oldProfile = profiles[profileId];
  portENTER_CRITICAL(&readingsLock);
  Profile &profile = profiles[profileId];
  profile = {};
  memcpy(profile.manufacturer, device.manufacturer, sizeof(profile.manufacturer));
  memcpy(profile.model, device.model, sizeof(profile.model));
  profile.measurementType = type;
  profile.temperature = temperature;
  profile.humidity = humidity;
  profile.batteryDp = batteryDp;
  profile.binaryDp = binaryDp;
  profile.binaryFunction = binaryFunction;
  profile.addTamper = tamper;
  profile.kpop = kpop;
  profile.kpopCluster = kpopCluster;
  profile.kpopAttribute = kpopAttribute;
  profile.kpopUnit = (kpop.dp || kpopCluster) ? kpopUnit : 0;
  SensorRecord &record = records[recordCount];
  record = {};
  latest[recordCount] = {};
  memcpy(record.ieee, device.ieee, sizeof(record.ieee));
  record.endpoint = device.endpoint;
  record.channel = channel;
  record.profileId = profileId;
  record.measurementType = type;
  if (existingProfile < 0) ++profileCount;
  ++recordCount;
  if (tamper) {
    auto &extra = records[recordCount];
    extra = record;
    extra.channel = tamperChannel;
    extra.measurementType = MeasurementType::IasTamper;
    latest[recordCount++] = {};
  }
  if (separateKpop) {
    SensorRecord &kpopRecord = records[recordCount];
    kpopRecord = {};
    latest[recordCount] = {};
    memcpy(kpopRecord.ieee, device.ieee, sizeof(kpopRecord.ieee));
    kpopRecord.endpoint = device.endpoint;
    kpopRecord.channel = kpopChannel;
    kpopRecord.profileId = profileId;
    kpopRecord.measurementType = MeasurementType::Kpop;
    ++recordCount;
  }
  portEXIT_CRITICAL(&readingsLock);
  if (!saveConfig()) {
    portENTER_CRITICAL(&readingsLock);
    if (existingProfile < 0) --profileCount;
    profiles[profileId] = oldProfile;
    recordCount -= 1 + separateKpop + tamper;
    portEXIT_CRITICAL(&readingsLock);
    SUPLA_LOG_WARNING("Zigbee profile rejected: configuration save failed");
    return false;
  }
  portENTER_CRITICAL(&readingsLock);
  discovered.recognized = true;
  portEXIT_CRITICAL(&readingsLock);
  restartPending = true;
  return true;
}

bool setBinaryFunction(const uint8_t ieee[8], uint8_t endpoint,
                       uint16_t function) {
  const int index = findRecord(ieee, endpoint, MeasurementType::VirtualBinary);
  if (index < 0 || records[index].profileId >= profileCount) return false;
  Supla::BinarySensorChannel binaryChannel;
  if (!binaryChannel.isFunctionValid(function)) return false;
  Profile &profile = profiles[records[index].profileId];
  const uint16_t previous = profile.binaryFunction;
  profile.binaryFunction = function;
  if (!saveConfig()) {
    profile.binaryFunction = previous;
    return false;
  }
  restartPending = true;
  return true;
}

bool setKpopUnit(const uint8_t ieee[8], uint8_t endpoint, uint8_t unit) {
  const int index = findRecord(ieee, endpoint, MeasurementType::Kpop);
  if (index < 0 || records[index].profileId >= profileCount || unit > 3)
    return false;
  Profile &profile = profiles[records[index].profileId];
  if (profile.kpopCluster == 0x0400 && unit != 1) return false;
  const uint8_t previous = profile.kpopUnit;
  profile.kpopUnit = unit;
  if (!saveConfig()) {
    profile.kpopUnit = previous;
    return false;
  }
  restartPending = true;
  return true;
}

bool isReady() { return stackStarted && !stackStopped && !restartScheduled; }

bool isPairingOpen() { return isReady() && pairingAllowed; }
uint16_t pairingSecondsRemaining() {
  if (!isPairingOpen()) return 0;
  const int32_t remaining = static_cast<int32_t>(pairingUntil - millis());
  return remaining > 0 ? (remaining + 999) / 1000 : 0;
}
bool pairingDeviceDetected() { return pairingDetected; }

bool restartRequired() { return restartPending; }

bool restartGateway() {
  if (!restartPending || restartScheduled) return false;
  restartScheduled = true;
  commitConfigBeforeRestart();
  SuplaDevice.scheduleSoftRestart(2000);
  return true;
}

bool closePairing() {
  if (!isReady()) return false;
  pairingAllowed = false;
  pairingClosePending = true;
  if (esp_zb_lock_acquire(0)) {
    Zigbee.closeNetwork();
    esp_zb_lock_release();
    pairingClosePending = false;
  }
  return true;
}

bool openPairing() {
  if (!isReady() || !esp_zb_lock_acquire(0)) return false;
  Zigbee.openNetwork(180);
  esp_zb_lock_release();
  pairingClosePending = false;
  pairingUntil = millis() + 180000;
  pairingDetected = false;
  pairingAllowed = true;
  meteringSelected = false;
  SUPLA_LOG_INFO("Zigbee pairing open for 180 seconds");
  return true;
}

bool removeDevice(const uint8_t ieee[8], uint8_t sourceEndpoint) {
  if (!ieee) return false;
  const int index = findRecord(ieee, sourceEndpoint);
  if (index < 0) return false;
  constexpr bool endpointOnly = false;
  if (!retainRemovedProfiles(ieee, endpointOnly)) {
    SUPLA_LOG_WARNING("Could not retain Zigbee profile before removing its channels");
    return false;
  }
  SensorRecord previous[kMaxSensors] = {};
  LatestReading previousLatest[kMaxSensors] = {};
  ButtonSignature previousButtons[kMaxSensors][3] = {};
  memcpy(previous, records, recordCount * sizeof(SensorRecord));
  memcpy(previousLatest, latest, recordCount * sizeof(LatestReading));
  memcpy(previousButtons, buttonSignatures, sizeof(buttonSignatures));
  const uint8_t previousCount = recordCount;
  recordCount = 0;
  for (uint8_t i = 0; i < previousCount; ++i)
    if (memcmp(previous[i].ieee, ieee, 8) != 0
#ifdef SUPLA_ZIGBEE_GENERIC
        || (endpointOnly && previous[i].endpoint != sourceEndpoint)
#endif
        ) {
      records[recordCount] = previous[i];
      latest[recordCount] = previousLatest[i];
      if (recordCount != i)
        memcpy(buttonSignatures[recordCount], buttonSignatures[i],
               sizeof(buttonSignatures[i]));
      ++recordCount;
    }
  for (uint8_t i = recordCount; i < previousCount; ++i)
    memset(buttonSignatures[i], 0, sizeof(buttonSignatures[i]));
  if (!saveConfig()) {
    memcpy(records, previous, previousCount * sizeof(SensorRecord));
    memcpy(latest, previousLatest, previousCount * sizeof(LatestReading));
    memcpy(buttonSignatures, previousButtons, sizeof(buttonSignatures));
    recordCount = previousCount;
    SUPLA_LOG_WARNING("Zigbee mapping save failed during removal");
    return false;
  }
  for (uint8_t i = 0; i < previousCount; ++i)
    if (memcmp(previous[i].ieee, ieee, 8) == 0
#ifdef SUPLA_ZIGBEE_GENERIC
        && (!endpointOnly || previous[i].endpoint == sourceEndpoint)
#endif
        ) {
      if (relays[i]) relays[i]->deactivate();
      if (lights[i]) lights[i]->deactivate();
      if (electricityMeters[i]) electricityMeters[i]->getChannel()->setStateOffline();
      const auto &record = previous[i];
      if (record.measurementType == MeasurementType::Temperature) {
        auto sensor = thermometers[i];
        if (sensor) sensor->setValue(TEMPERATURE_NOT_AVAILABLE);
      } else if (record.measurementType == MeasurementType::Humidity) {
        auto sensor = hygrometers[i];
        if (sensor) sensor->setValue(HUMIDITY_NOT_AVAILABLE);
      } else if (record.measurementType == MeasurementType::VirtualBinary ||
                 record.measurementType == MeasurementType::IasTamper) {
        auto binarySensor = binarySensors[i];
        if (binarySensor) binarySensor->clear();
      } else {
        auto sensor = sensors[i];
        if (sensor) {
          sensor->setTemp(TEMPERATURE_NOT_AVAILABLE);
          sensor->setHumi(HUMIDITY_NOT_AVAILABLE);
        }
      }
      if (auto *measurement = kpopSensors[i]) measurement->setValue(NAN);
    }
  uint8_t retained = 0;
  for (uint8_t i = 0; i < previousCount; ++i) {
    if (memcmp(previous[i].ieee, ieee, 8) == 0
#ifdef SUPLA_ZIGBEE_GENERIC
        && (!endpointOnly || previous[i].endpoint == sourceEndpoint)
#endif
        ) continue;
    relays[retained] = relays[i];
    lights[retained] = lights[i];
    electricityMeters[retained] = electricityMeters[i];
    meterReadings[retained] = meterReadings[i];
    sensors[retained] = sensors[i];
    thermometers[retained] = thermometers[i];
    hygrometers[retained] = hygrometers[i];
    binarySensors[retained] = binarySensors[i];
    binaryInitialReads[retained] = binaryInitialReads[i];
    binaryValueReceived[retained] = binaryValueReceived[i];
    climateStartup[retained] = climateStartup[i];
    kpopSensors[retained] = kpopSensors[i];
    buttonTriggers[retained] = buttonTriggers[i];
    localActionSlots[retained] = localActionSlots[i];
    ++retained;
  }
  for (uint8_t i = retained; i < previousCount; ++i) {
    relays[i] = nullptr;
    lights[i] = nullptr;
    electricityMeters[i] = nullptr;
    meterReadings[i] = {};
    sensors[i] = nullptr;
    thermometers[i] = nullptr;
    hygrometers[i] = nullptr;
    binarySensors[i] = nullptr;
    binaryInitialReads[i] = {};
    binaryValueReceived[i] = false;
    climateStartup[i] = 0;
    kpopSensors[i] = nullptr;
    buttonTriggers[i] = nullptr;
  }
  portENTER_CRITICAL(&eventLock);
  eventQueueCount = 0;
  eventQueueHead = 0;
  portEXIT_CRITICAL(&eventLock);
  ZigbeeInterview::Info interview = {};
  const bool hasInterview = ZigbeeInterview::get(ieee, &interview);
  portENTER_CRITICAL(&readingsLock);
  memset(pending, 0, sizeof(pending));
  if (!discoveryPresent || discovered.endpoint != sourceEndpoint ||
      memcmp(discovered.ieee, ieee, 8) != 0) {
    discovered = {};
    deviceLastCommandPresent = false;
  }
  memcpy(discovered.ieee, ieee, 8);
  discovered.endpoint = sourceEndpoint;
  if (hasInterview) {
    memcpy(discovered.manufacturer, interview.manufacturer, sizeof(discovered.manufacturer));
    memcpy(discovered.model, interview.model, sizeof(discovered.model));
    discoveredShortAddress = interview.nwk;
  }
  discovered.recognized = hasInterview &&
      (findStoredProfile(discovered.manufacturer, discovered.model) >= 0 ||
       ZigbeeDefinitions::find(interview) != nullptr);
  discoveryPresent = true;
  portEXIT_CRITICAL(&readingsLock);
  restartPending = true;
  SUPLA_LOG_INFO("Zigbee device removed from %u SUPLA channel(s)",
                 static_cast<unsigned>(previousCount - recordCount));
  return true;
}

bool forgetNetworkDevice(const uint8_t ieee[8]) {
  if (!ieee) return false;
  for (uint8_t i = 0; i < recordCount; ++i)
    if (memcmp(records[i].ieee, ieee, 8) == 0) return false;
  ZigbeeInterview::Info previous = {};
  const bool hasInterview = ZigbeeInterview::get(ieee, &previous);
  portENTER_CRITICAL(&readingsLock);
  const bool isDiscovered = discoveryPresent &&
      memcmp(discovered.ieee, ieee, sizeof(discovered.ieee)) == 0;
  portEXIT_CRITICAL(&readingsLock);
  if (hasInterview) {
    if (!ZigbeeInterview::forget(ieee)) return false;
  } else if (!isDiscovered) {
    return false;
  }
  if (saveConfig()) {
    portENTER_CRITICAL(&readingsLock);
    if (discoveryPresent &&
        memcmp(discovered.ieee, ieee, sizeof(discovered.ieee)) == 0) {
      discovered = {};
      discoveryPresent = false;
      deviceLastCommandPresent = false;
    }
    portEXIT_CRITICAL(&readingsLock);
    if (isReady()) {
      memcpy(leavingIeee, ieee, sizeof(leavingIeee));
      leavePending = true;
    }
    return true;
  }
  if (hasInterview)
    ZigbeeInterview::restore(ieee, previous.manufacturer, previous.model,
                             previous.endpointCount, previous.signature);
  return false;
}
}  // namespace ZigbeeBridge

#endif
