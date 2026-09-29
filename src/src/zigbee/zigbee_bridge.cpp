#include "zigbee_bridge.h"

#ifdef SUPLA_ZIGBEE

#include <Arduino.h>

#if !defined(CONFIG_IDF_TARGET_ESP32C6) || !defined(ZIGBEE_MODE_ZCZR)
#error "SUPLA_ZIGBEE requires ESP32-C6 in Zigbee coordinator mode"
#endif

#include <Zigbee.h>
#include <esp_coexist.h>
#include <aps/esp_zigbee_aps.h>
#include <SuplaDevice.h>
#include <LittleFS.h>
#include <supla/log_wrapper.h>
#include <supla/network/network.h>
#include <supla/sensor/virtual_therm_hygro_meter.h>
#include <supla/sensor/virtual_thermometer.h>
#include <supla/sensor/virtual_hygromometer.h>

#include "../device/device_config.h"

#include <cmath>

bool zb_apsde_data_indication_handler(esp_zb_apsde_data_ind_t frame);

namespace {
constexpr uint16_t kTuyaCluster = 0xEF00;
constexpr char kZigbeeConfig[] = "/supla/zigbee";
constexpr char kZigbeeConfigTemp[] = "/supla/zigbee.tmp";
ZigbeeThermostat endpoint(1);
class DiagnosticEndpoint : public ZigbeeEP {
 public:
  DiagnosticEndpoint();
  void findEndpoint(esp_zb_zdo_match_desc_req_param_t *request) override;
  void zbReadBasicCluster(const esp_zb_zcl_attribute_t *attribute) override;

 private:
  static void found(esp_zb_zdp_status_t status, uint16_t address,
                    uint8_t sourceEndpoint, void *context);
};
DiagnosticEndpoint diagnosticEndpoint;
constexpr uint8_t kStorageVersion = 3;
constexpr uint8_t kMaxSensors = 16;
constexpr uint8_t kMaxNetworkDevices = 16;
constexpr uint8_t kNetworkQueueSize = 16;
constexpr uint16_t kDeviceAnnounceCluster = 0x0013;
enum class NetworkEventType : uint8_t { Announce, Leave };
struct NetworkEvent {
  uint8_t ieee[8];
  uint16_t nwk;
  uint8_t flags;
  NetworkEventType type;
};
struct SensorRecord {
  uint8_t ieee[8];
  uint8_t endpoint;
  uint8_t channel;
  uint8_t profileId;
  ZigbeeBridge::MeasurementType measurementType;
};
static_assert(sizeof(SensorRecord) == 12, "Invalid Zigbee sensor record size");
struct Profile {
  char manufacturer[33];
  char model[33];
  ZigbeeBridge::MeasurementType measurementType;
  ZigbeeBridge::Source temperature;
  ZigbeeBridge::Source humidity;
};
constexpr uint8_t kBuiltinProfile = 0xFE;
constexpr uint8_t kStandardProfile = 0xFF;
struct PendingReading {
  uint8_t ieee[8];
  uint8_t endpoint;
  float temperature;
  float humidity;
  bool hasTemperature;
  bool hasHumidity;
  bool occupied;
  ZigbeeBridge::MeasurementType measurementType;
  uint8_t profileId;
};
SensorRecord records[kMaxSensors] = {};
struct LatestReading {
  float temperature;
  float humidity;
  bool hasTemperature;
  bool hasHumidity;
};
LatestReading latest[kMaxSensors] = {};
Supla::Sensor::VirtualThermHygroMeter *sensors[kMaxSensors] = {};
Supla::Sensor::VirtualThermometer *thermometers[BASE_TEMP_HUMID - BASE_TEMP] = {};
Supla::Sensor::VirtualHygroMeter *hygrometers[BASE_TEMP_PRESS - BASE_TEMP_HUMID] = {};
PendingReading pending[kMaxSensors] = {};
Profile profiles[kMaxSensors] = {};
uint8_t recordCount = 0;
uint8_t profileCount = 0;
uint16_t channelMask = 0;
uint8_t temperatureMask = 0;
uint8_t humidityMask = 0;
portMUX_TYPE readingsLock = portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE networkLock = portMUX_INITIALIZER_UNLOCKED;
NetworkEvent networkQueue[kNetworkQueueSize] = {};
ZigbeeBridge::NetworkDevice networkDevices[kMaxNetworkDevices] = {};
uint8_t networkQueueHead = 0;
uint8_t networkQueueCount = 0;
uint8_t networkRecordCount = 0;
uint16_t networkEventsDropped = 0;
ZigbeeBridge::DiscoveredDevice discovered = {};
uint16_t discoveredShortAddress = 0xFFFF;
bool discoveryPresent = false;
bool discoveryQueryPending = false;
bool tuyaQueryPending = false;
bool stackStarted = false;
bool stackStopped = false;
bool stackAttempted = false;
bool restartScheduled = false;
bool pairingAllowed = false;
uint32_t pairingUntil = 0;
bool leavePending = false;
uint8_t leavingIeee[8] = {};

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
    const uint32_t seenAt = millis();
    portENTER_CRITICAL(&networkLock);
    int index = -1;
    for (uint8_t i = 0; i < networkRecordCount; ++i)
      if (memcmp(networkDevices[i].ieee, event.ieee, 8) == 0) {
        index = i;
        break;
      }
    if (index < 0) {
      if (event.type == NetworkEventType::Leave) {
        portEXIT_CRITICAL(&networkLock);
        continue;
      }
      if (networkRecordCount == kMaxNetworkDevices) {
        portEXIT_CRITICAL(&networkLock);
        SUPLA_LOG_WARNING("Zigbee device registry full");
        continue;
      }
      index = networkRecordCount++;
      networkDevices[index] = {};
      memcpy(networkDevices[index].ieee, event.ieee, 8);
    }
    auto &device = networkDevices[index];
    device.lastSeen = seenAt;
    if (event.type == NetworkEventType::Leave) {
      device.state = ZigbeeBridge::NetworkState::Left;
    } else {
      const bool rejoin = device.nwk != 0 ||
                          device.state == ZigbeeBridge::NetworkState::Left;
      device.nwk = event.nwk;
      device.flags = event.flags;
      device.state = rejoin ? ZigbeeBridge::NetworkState::Rejoined
                            : ZigbeeBridge::NetworkState::Joined;
    }
    portEXIT_CRITICAL(&networkLock);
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

int findProfile(const char *manufacturer, const char *model) {
  // Temporarily ignore the stored profile for this sensor while testing
  // the unknown-device flow. The built-in profile is disabled below.
  if (strcmp(manufacturer, "_TZE200_vvmbj46n") == 0 &&
      strcmp(model, "TS0601") == 0)
    return -1;
  return findStoredProfile(manufacturer, model);
}

bool builtinProfile(const char *manufacturer, const char *model) {
  // Temporarily disabled to test the unknown-device profile wizard.
  // return strcmp(manufacturer, "_TZE200_vvmbj46n") == 0 &&
  //        strcmp(model, "TS0601") == 0;
  return false;
}

DiagnosticEndpoint::DiagnosticEndpoint() : ZigbeeEP(2) {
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

void DiagnosticEndpoint::findEndpoint(esp_zb_zdo_match_desc_req_param_t *request) {
  uint16_t cluster = ESP_ZB_ZCL_CLUSTER_ID_BASIC;
  request->profile_id = ESP_ZB_AF_HA_PROFILE_ID;
  request->num_in_clusters = 1;
  request->num_out_clusters = 0;
  request->cluster_list = &cluster;
  esp_zb_zdo_match_cluster(request, found, this);
}

void DiagnosticEndpoint::found(esp_zb_zdp_status_t status, uint16_t address,
                               uint8_t sourceEndpoint, void *) {
  if (status != ESP_ZB_ZDP_STATUS_SUCCESS || !sourceEndpoint) return;
  uint8_t ieee[8] = {};
  if (esp_zb_ieee_address_by_short(address, ieee) != ESP_OK) return;
  portENTER_CRITICAL(&readingsLock);
  if (!discoveryPresent || discovered.endpoint != sourceEndpoint ||
      memcmp(discovered.ieee, ieee, sizeof(ieee)) != 0) {
    discovered = {};
    memcpy(discovered.ieee, ieee, sizeof(ieee));
    discovered.endpoint = sourceEndpoint;
  }
  discoveredShortAddress = address;
  discoveryPresent = true;
  discoveryQueryPending = true;
  portEXIT_CRITICAL(&readingsLock);
  SUPLA_LOG_INFO("Zigbee device detected: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X, endpoint %u",
                 ieee[7], ieee[6], ieee[5], ieee[4], ieee[3], ieee[2],
                 ieee[1], ieee[0], sourceEndpoint);
}

void DiagnosticEndpoint::zbReadBasicCluster(const esp_zb_zcl_attribute_t *attribute) {
  if (!attribute || attribute->data.type != ESP_ZB_ZCL_ATTR_TYPE_CHAR_STRING ||
      !attribute->data.value ||
      (attribute->id != ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID &&
       attribute->id != ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID))
    return;
  const auto *value = static_cast<const uint8_t *>(attribute->data.value);
  const uint8_t length = value[0];
  if (length > 32) return;
  char text[33] = {};
  for (uint8_t i = 0; i < length; ++i) {
    const char c = static_cast<char>(value[i + 1]);
    text[i] = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
                      (c >= 'a' && c <= 'z') || c == '_' || c == '-' ||
                      c == '.' || c == ' ' ? c : '?';
  }
  portENTER_CRITICAL(&readingsLock);
  if (discoveryPresent) {
    char *target = attribute->id == ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID
                       ? discovered.manufacturer : discovered.model;
    memcpy(target, text, sizeof(text));
    const bool builtin = builtinProfile(discovered.manufacturer, discovered.model);
    const bool configured = findProfile(discovered.manufacturer, discovered.model) >= 0;
    discovered.recognized = builtin || configured;
    if (builtin)
      for (uint8_t i = 0; i < recordCount; ++i)
        if (records[i].endpoint == discovered.endpoint &&
            memcmp(records[i].ieee, discovered.ieee, 8) == 0 &&
            records[i].profileId == kStandardProfile)
          records[i].profileId = kBuiltinProfile;
    if (strcmp(discovered.model, "TS0601") == 0) tuyaQueryPending = true;
  }
  portEXIT_CRITICAL(&readingsLock);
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
  if (isSuplaChannelConfigured(number)) return true;
  for (auto element = Supla::Element::begin(); element; element = element->next()) {
    if ((element->getChannel() && element->getChannel()->getChannelNumber() == number) ||
        (element->getSecondaryChannel() &&
         element->getSecondaryChannel()->getChannelNumber() == number))
      return true;
  }
  return false;
}

bool channelReserved(uint8_t channel) {
  if (channel >= BASE_TEMP && channel < BASE_TEMP_HUMID)
    return temperatureMask & (1u << (channel - BASE_TEMP));
  if (channel >= BASE_TEMP_HUMID && channel < BASE_TEMP_HUMID + kMaxSensors)
    return channelMask & (1u << (channel - BASE_TEMP_HUMID));
  return false;
}

void reserveChannel(uint8_t channel, ZigbeeBridge::MeasurementType type) {
  if (channel >= BASE_TEMP && channel < BASE_TEMP_HUMID)
    temperatureMask |= 1u << (channel - BASE_TEMP);
  else if (channel >= BASE_TEMP_HUMID &&
           channel < BASE_TEMP_HUMID + kMaxSensors) {
    const uint8_t offset = channel - BASE_TEMP_HUMID;
    channelMask |= 1u << offset;
    if (type == ZigbeeBridge::MeasurementType::Humidity && offset < 8)
      humidityMask |= 1u << offset;
  }
}

bool recordUsesChannel(uint8_t channel) {
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].channel == channel) return true;
  return false;
}

bool validChannelForType(uint8_t channel,
                         ZigbeeBridge::MeasurementType type) {
  if (type == ZigbeeBridge::MeasurementType::Temperature)
    return channel >= BASE_TEMP && channel < BASE_TEMP_HUMID;
  if (type == ZigbeeBridge::MeasurementType::Humidity)
    return channel >= BASE_TEMP_HUMID && channel < BASE_TEMP_PRESS;
  return type == ZigbeeBridge::MeasurementType::TemperatureHumidity &&
         channel >= BASE_TEMP_HUMID &&
         channel < BASE_TEMP_HUMID + kMaxSensors;
}

uint8_t freeChannel(ZigbeeBridge::MeasurementType type) {
  const uint8_t begin = type == ZigbeeBridge::MeasurementType::Temperature
                            ? BASE_TEMP : BASE_TEMP_HUMID;
  const uint8_t end = type == ZigbeeBridge::MeasurementType::Temperature
                          ? BASE_TEMP_HUMID : BASE_TEMP_PRESS;
  for (uint8_t candidate = begin; candidate < end; ++candidate) {
    if (!channelReserved(candidate) || recordUsesChannel(candidate)) continue;
    const uint8_t offset = candidate - begin;
    if (type == ZigbeeBridge::MeasurementType::Temperature &&
        thermometers[offset]) return candidate;
    if (type == ZigbeeBridge::MeasurementType::Humidity &&
        (humidityMask & (1u << offset)) && hygrometers[offset]) return candidate;
    if (type == ZigbeeBridge::MeasurementType::TemperatureHumidity &&
        !(humidityMask & (1u << offset)) && sensors[offset]) return candidate;
  }
  for (uint8_t candidate = begin; candidate < end; ++candidate)
    if (candidate < SUPLA_CHANNELMAXCOUNT && !channelReserved(candidate) &&
        !channelUsed(candidate)) return candidate;
  return 0xFF;
}

bool loadConfig() {
  if (!LittleFS.begin()) return false;
  File file = LittleFS.open(kZigbeeConfig, "r");
  if (!file) {
    LittleFS.end();
    return false;
  }
  uint8_t header[7] = {};
  bool valid = file.read(header, sizeof(header)) == sizeof(header) &&
               header[0] == kStorageVersion && header[1] <= kMaxSensors &&
               header[6] <= kMaxSensors;
  if (valid) {
    channelMask = header[2] | (static_cast<uint16_t>(header[3]) << 8);
    temperatureMask = header[4] & 0x1F;
    humidityMask = header[5] & 0x1F;
    for (uint8_t i = 0; valid && i < header[1]; ++i) {
      SensorRecord record = {};
      valid = file.read(reinterpret_cast<uint8_t *>(&record), sizeof(record)) == sizeof(record);
      if (!valid || !record.endpoint || record.channel >= SUPLA_CHANNELMAXCOUNT ||
          channelUsed(record.channel) || recordUsesChannel(record.channel) ||
          !validChannelForType(record.channel, record.measurementType) ||
          (record.profileId >= header[6] &&
           record.profileId != kBuiltinProfile &&
           record.profileId != kStandardProfile)) {
        valid = false;
        break;
      }
      records[recordCount++] = record;
      reserveChannel(record.channel, record.measurementType);
    }
    for (uint8_t i = 0; valid && i < header[6]; ++i) {
      uint8_t sizes[2] = {};
      valid = file.read(&sizes[0], 1) == 1 && sizes[0] <= 32;
      if (!valid) break;
      Profile &profile = profiles[profileCount];
      valid = file.read(reinterpret_cast<uint8_t *>(profile.manufacturer), sizes[0]) == sizes[0] &&
              file.read(&sizes[1], 1) == 1 && sizes[1] <= 32;
      if (!valid) break;
      valid = file.read(reinterpret_cast<uint8_t *>(profile.model), sizes[1]) == sizes[1];
      uint8_t fields[5] = {};
      valid = valid && file.read(fields, sizeof(fields)) == sizeof(fields);
      if (!valid) break;
      profile.measurementType = static_cast<ZigbeeBridge::MeasurementType>(fields[0]);
      profile.temperature = {fields[1], fields[2]};
      profile.humidity = {fields[3], fields[4]};
      valid = profile.manufacturer[0] && profile.model[0] &&
              profile.measurementType >= ZigbeeBridge::MeasurementType::Temperature &&
              profile.measurementType <= ZigbeeBridge::MeasurementType::Humidity &&
              (profile.measurementType == ZigbeeBridge::MeasurementType::Humidity ||
               (profile.temperature.dp &&
                (profile.temperature.divisor == 1 || profile.temperature.divisor == 10 ||
                 profile.temperature.divisor == 100))) &&
              (profile.measurementType == ZigbeeBridge::MeasurementType::Temperature ||
               (profile.humidity.dp &&
                (profile.humidity.divisor == 1 || profile.humidity.divisor == 10 ||
                 profile.humidity.divisor == 100)));
      ++profileCount;
    }
    valid = valid && !file.available();
  }
  file.close();
  LittleFS.end();
  if (!valid) {
    recordCount = profileCount = 0;
    channelMask = temperatureMask = humidityMask = 0;
    return false;
  }
  return true;
}

bool saveConfig() {
  if (!LittleFS.begin()) return false;
  LittleFS.mkdir("/supla");
  File file = LittleFS.open(kZigbeeConfigTemp, "w");
  bool valid = static_cast<bool>(file);
  if (valid) {
    uint8_t header[] = {kStorageVersion, recordCount,
                        static_cast<uint8_t>(channelMask),
                        static_cast<uint8_t>(channelMask >> 8),
                        temperatureMask, humidityMask, profileCount};
    valid = file.write(header, sizeof(header)) == sizeof(header) &&
            file.write(reinterpret_cast<const uint8_t *>(records),
                       recordCount * sizeof(SensorRecord)) ==
                recordCount * sizeof(SensorRecord);
    for (uint8_t i = 0; valid && i < profileCount; ++i) {
      const auto &profile = profiles[i];
      const uint8_t manufacturerSize = strlen(profile.manufacturer);
      const uint8_t modelSize = strlen(profile.model);
      uint8_t fields[] = {static_cast<uint8_t>(profile.measurementType),
                          profile.temperature.dp, profile.temperature.divisor,
                          profile.humidity.dp, profile.humidity.divisor};
      valid = file.write(manufacturerSize) == 1 &&
              file.write(reinterpret_cast<const uint8_t *>(profile.manufacturer), manufacturerSize) == manufacturerSize &&
              file.write(modelSize) == 1 &&
              file.write(reinterpret_cast<const uint8_t *>(profile.model), modelSize) == modelSize &&
              file.write(fields, sizeof(fields)) == sizeof(fields);
    }
    file.close();
  }
  if (valid) valid = LittleFS.rename(kZigbeeConfigTemp, kZigbeeConfig);
  if (!valid) LittleFS.remove(kZigbeeConfigTemp);
  LittleFS.end();
  return valid;
}

int findRecord(const uint8_t ieee[8], uint8_t sourceEndpoint) {
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].endpoint == sourceEndpoint &&
        memcmp(records[i].ieee, ieee, 8) == 0)
      return i;
  return -1;
}

void queueReading(float value, bool isTemperature, uint8_t sourceEndpoint,
                  esp_zb_zcl_addr_t source,
                  ZigbeeBridge::MeasurementType measurementType =
                      ZigbeeBridge::MeasurementType::TemperatureHumidity,
                  uint8_t profileId = kStandardProfile) {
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

  portENTER_CRITICAL(&readingsLock);
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].endpoint == sourceEndpoint &&
        memcmp(records[i].ieee, ieee, sizeof(ieee)) == 0) {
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
        pending[i].measurementType = measurementType;
        pending[i].profileId = profileId;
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

void receiveTemperature(float value, uint8_t sourceEndpoint, esp_zb_zcl_addr_t source) {
  queueReading(value, true, sourceEndpoint, source);
}

void receiveHumidity(float value, uint8_t sourceEndpoint, esp_zb_zcl_addr_t source) {
  queueReading(value, false, sourceEndpoint, source);
}

bool receiveTuya(esp_zb_apsde_data_ind_t frame) {
  if (frame.status != 0 || frame.cluster_id != kTuyaCluster ||
      frame.profile_id != ESP_ZB_AF_HA_PROFILE_ID || frame.dst_endpoint != 1 ||
      frame.src_endpoint == 0 || !frame.asdu || frame.asdu_length < 9)
    return false;
  uint8_t ieee[8] = {};
  if (esp_zb_ieee_address_by_short(frame.src_short_addr, ieee) != ESP_OK)
    return false;
  const uint8_t *data = frame.asdu;
  const uint32_t frameSize = frame.asdu_length;
  if ((data[0] & 0x03) != 0x01) return false;
  const uint8_t headerSize = (data[0] & 0x04) ? 5 : 3;
  if (frameSize < headerSize + 6) return false;
  const uint8_t command = data[headerSize - 1];
  if (command != 0x01 && command != 0x02) return false;
  data += headerSize;
  const uint32_t size = frameSize - headerSize;
  for (uint32_t offset = 2; offset + 4 <= size;) {
    const uint8_t dp = data[offset];
    const uint8_t type = data[offset + 1];
    const uint16_t length = (static_cast<uint16_t>(data[offset + 2]) << 8) |
                            data[offset + 3];
    offset += 4;
    if (length > size - offset) break;
    if (length && length <= 4 &&
        (type == 0x02 || type == 0x01 || type == 0x04)) {
      uint32_t raw = 0;
      for (uint8_t i = 0; i < length; ++i)
        raw = (raw << 8) | data[offset + i];
      if (type == 0x02 && length < 4 && (data[offset] & 0x80))
        raw |= 0xFFFFFFFFu << (length * 8);
      const int32_t value = static_cast<int32_t>(raw);
      uint8_t profileId = kStandardProfile;
      ZigbeeBridge::MeasurementType measurementType =
          ZigbeeBridge::MeasurementType::TemperatureHumidity;
      ZigbeeBridge::Source temperature = {};
      ZigbeeBridge::Source humidity = {};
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
        if (builtinProfile(discovered.manufacturer, discovered.model)) {
          profileId = kBuiltinProfile;
          temperature = {1, 10};
          humidity = {2, 1};
        } else {
          const int found = findProfile(discovered.manufacturer, discovered.model);
          if (found >= 0) profileId = found;
        }
      }
      for (uint8_t i = 0; i < recordCount; ++i)
        if (records[i].endpoint == frame.src_endpoint &&
            memcmp(records[i].ieee, ieee, sizeof(ieee)) == 0 &&
            records[i].profileId != kStandardProfile)
          profileId = records[i].profileId;
      if (profileId < profileCount) {
        const auto &profile = profiles[profileId];
        measurementType = profile.measurementType;
        temperature = profile.temperature;
        humidity = profile.humidity;
      }
      portEXIT_CRITICAL(&readingsLock);
      if (profileId != kStandardProfile) {
        esp_zb_zcl_addr_t source = {};
        source.addr_type = ESP_ZB_ZCL_ADDR_TYPE_SHORT;
        source.u.short_addr = frame.src_short_addr;
        if (dp == temperature.dp && temperature.divisor)
          queueReading(static_cast<float>(value) / temperature.divisor, true,
                       frame.src_endpoint, source, measurementType, profileId);
        if (dp == humidity.dp && humidity.divisor)
          queueReading(static_cast<float>(value) / humidity.divisor, false,
                       frame.src_endpoint, source, measurementType, profileId);
      }
    }
    offset += length;
  }
  return true;
}

bool apsHandler(esp_zb_apsde_data_ind_t frame) {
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
void begin() {
  loadConfig();
  for (uint8_t offset = 0; offset < BASE_TEMP_HUMID - BASE_TEMP; ++offset) {
    if (!(temperatureMask & (1u << offset))) continue;
    const uint8_t channel = BASE_TEMP + offset;
    if (channelUsed(channel)) continue;
    thermometers[offset] = new Supla::Sensor::VirtualThermometer;
    thermometers[offset]->getChannel()->setChannelNumber(channel);
  }
  for (uint8_t offset = 0; offset < kMaxSensors; ++offset) {
    if (!(channelMask & (1u << offset))) continue;
    const uint8_t channel = BASE_TEMP_HUMID + offset;
    if (channelUsed(channel)) {
      SUPLA_LOG_WARNING("Zigbee channel %u already in use", channel);
      continue;
    }
    if (offset < BASE_TEMP_PRESS - BASE_TEMP_HUMID &&
        (humidityMask & (1u << offset))) {
      hygrometers[offset] = new Supla::Sensor::VirtualHygroMeter;
      hygrometers[offset]->getChannel()->setChannelNumber(channel);
    } else {
      sensors[offset] = new Supla::Sensor::VirtualThermHygroMeter;
      sensors[offset]->getChannel()->setChannelNumber(channel);
    }
  }
  endpoint.setManufacturerAndModel("Supla", "ZigbeeBridge");
  endpoint.allowMultipleBinding(true);
  endpoint.onTempReceiveWithSource(receiveTemperature);
  endpoint.onHumidityReceiveWithSource(receiveHumidity);
  Zigbee.addEndpoint(&endpoint);
  Zigbee.allowMultiEndpointBinding(true);
  Zigbee.addEndpoint(&diagnosticEndpoint);
}

void loop() {
  processNetworkEvents();
  if (SuplaDevice.getDeviceMode() == Supla::DEVICE_MODE_CONFIG) {
    if (stackStarted && !stackStopped) {
      Zigbee.stop();
      stackStopped = true;
      pairingAllowed = false;
      SUPLA_LOG_INFO("Zigbee paused in configuration mode");
    }
  } else if (SuplaDevice.getDeviceMode() == Supla::DEVICE_MODE_NORMAL) {
    if (!Supla::Network::IsReady()) {
      if (stackStarted && !stackStopped) {
        Zigbee.stop();
        stackStopped = true;
        pairingAllowed = false;
        SUPLA_LOG_INFO("Zigbee paused while WiFi reconnects");
      }
    } else if (SuplaDevice.getCurrentStatus() == STATUS_REGISTERED_AND_READY &&
               !stackAttempted) {
      stackAttempted = true;
      if (esp_coex_wifi_i154_enable() != ESP_OK) {
        SUPLA_LOG_ERROR("WiFi/Zigbee coexistence failed to start");
        return;
      }
      stackStarted = Zigbee.begin(ZIGBEE_COORDINATOR);
      if (!stackStarted) {
        SUPLA_LOG_ERROR("Zigbee coordinator failed to start");
      } else {
        esp_zb_aps_data_indication_handler_register(apsHandler);
        SUPLA_LOG_INFO("Zigbee coordinator started");
      }
    } else if (SuplaDevice.getCurrentStatus() == STATUS_REGISTERED_AND_READY &&
               stackStarted && stackStopped) {
      Zigbee.start();
      stackStopped = false;
      SUPLA_LOG_INFO("Zigbee resumed");
    }
  }

  if (pairingAllowed && static_cast<int32_t>(millis() - pairingUntil) >= 0) {
    pairingAllowed = false;
    if (stackStarted && !stackStopped) Zigbee.closeNetwork();
  }
  if (stackStarted && !stackStopped && discoveryQueryPending &&
      esp_zb_lock_acquire(0)) {
    uint16_t address = 0xFFFF;
    uint8_t sourceEndpoint = 0;
    portENTER_CRITICAL(&readingsLock);
    if (discoveryQueryPending) {
      address = discoveredShortAddress;
      sourceEndpoint = discovered.endpoint;
      discoveryQueryPending = false;
    }
    portEXIT_CRITICAL(&readingsLock);
    if (address != 0xFFFF && sourceEndpoint) {
      uint16_t attributes[] = {
          ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID,
          ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID};
      esp_zb_zcl_read_attr_cmd_t request = {};
      request.address_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT;
      request.zcl_basic_cmd.src_endpoint = 2;
      request.zcl_basic_cmd.dst_endpoint = sourceEndpoint;
      request.zcl_basic_cmd.dst_addr_u.addr_short = address;
      request.clusterID = ESP_ZB_ZCL_CLUSTER_ID_BASIC;
      request.attr_number = 2;
      request.attr_field = attributes;
      esp_zb_zcl_read_attr_cmd_req(&request);
    }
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
      uint8_t command[] = {0x01, 0x00, 0x03};
      esp_zb_apsde_data_req_t request = {};
      request.dst_addr_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT;
      request.dst_addr.addr_short = address;
      request.dst_endpoint = sourceEndpoint;
      request.src_endpoint = 1;
      request.profile_id = ESP_ZB_AF_HA_PROFILE_ID;
      request.cluster_id = kTuyaCluster;
      request.asdu = command;
      request.asdu_length = sizeof(command);
      request.tx_options = ESP_ZB_APSDE_TX_OPT_ACK_TX;
      if (esp_zb_aps_data_request(&request) == ESP_OK)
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

  int index = findRecord(reading.ieee, reading.endpoint);
  if (index < 0) return;
  const auto &record = records[index];
  if (record.measurementType == MeasurementType::Temperature) {
    auto sensor = thermometers[record.channel - BASE_TEMP];
    if (sensor && reading.hasTemperature) sensor->setValue(reading.temperature);
  } else if (record.measurementType == MeasurementType::Humidity) {
    auto sensor = hygrometers[record.channel - BASE_TEMP_HUMID];
    if (sensor && reading.hasHumidity) sensor->setValue(reading.humidity);
  } else {
    auto sensor = sensors[record.channel - BASE_TEMP_HUMID];
    if (sensor) {
      if (reading.hasTemperature) sensor->setTemp(reading.temperature);
      if (reading.hasHumidity) sensor->setHumi(reading.humidity);
    }
  }
}

uint8_t deviceCount() { return recordCount; }

uint8_t networkDeviceCount() {
  portENTER_CRITICAL(&networkLock);
  const uint8_t count = networkRecordCount;
  portEXIT_CRITICAL(&networkLock);
  return count;
}

bool getNetworkDevice(uint8_t index, NetworkDevice *info) {
  if (!info) return false;
  portENTER_CRITICAL(&networkLock);
  const bool found = index < networkRecordCount;
  if (found) *info = networkDevices[index];
  portEXIT_CRITICAL(&networkLock);
  return found;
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
  portEXIT_CRITICAL(&readingsLock);
  return true;
}

bool getDiscoveredDevice(DiscoveredDevice *info) {
  if (!info) return false;
  portENTER_CRITICAL(&readingsLock);
  const bool present = discoveryPresent;
  if (present) *info = discovered;
  portEXIT_CRITICAL(&readingsLock);
  if (present) {
    info->addedToSupla = findRecord(info->ieee, info->endpoint) >= 0;
    if (info->addedToSupla) info->recognized = true;
  }
  return present;
}

bool addDiscovered(const uint8_t ieee[8], uint8_t endpoint) {
  if (!ieee || !endpoint || !isReady() || recordCount >= kMaxSensors ||
      findRecord(ieee, endpoint) >= 0)
    return false;
  DiscoveredDevice device = {};
  if (!getDiscoveredDevice(&device) || memcmp(device.ieee, ieee, 8) != 0 ||
      device.endpoint != endpoint || !device.manufacturer[0] ||
      !device.model[0])
    return false;
  const int profileId = findStoredProfile(device.manufacturer, device.model);
  if (profileId < 0) return false;
  const MeasurementType type = profiles[profileId].measurementType;
  const uint8_t channel = freeChannel(type);
  if (channel == 0xFF) return false;
  const bool newChannel = !channelReserved(channel);
  const uint16_t oldChannelMask = channelMask;
  const uint8_t oldTemperatureMask = temperatureMask;
  const uint8_t oldHumidityMask = humidityMask;
  portENTER_CRITICAL(&readingsLock);
  SensorRecord &record = records[recordCount];
  record = {};
  latest[recordCount] = {};
  memcpy(record.ieee, device.ieee, sizeof(record.ieee));
  record.endpoint = endpoint;
  record.channel = channel;
  record.profileId = profileId;
  record.measurementType = type;
  ++recordCount;
  reserveChannel(channel, type);
  portEXIT_CRITICAL(&readingsLock);
  if (!saveConfig()) {
    portENTER_CRITICAL(&readingsLock);
    --recordCount;
    channelMask = oldChannelMask;
    temperatureMask = oldTemperatureMask;
    humidityMask = oldHumidityMask;
    portEXIT_CRITICAL(&readingsLock);
    return false;
  }
  if (newChannel) {
    restartScheduled = true;
    SuplaDevice.scheduleSoftRestart(2000);
  }
  return true;
}

bool configureDiscovered(MeasurementType type, Source temperature,
                         Source humidity) {
  if (!isReady() || recordCount >= kMaxSensors ||
      type < MeasurementType::Temperature || type > MeasurementType::Humidity)
    return false;
  DiscoveredDevice device = {};
  if (!getDiscoveredDevice(&device) || !device.manufacturer[0] ||
      !device.model[0] || device.recognized ||
      findProfile(device.manufacturer, device.model) >= 0)
    return false;
  const int existingProfile = findStoredProfile(device.manufacturer, device.model);
  if (existingProfile < 0 && profileCount >= kMaxSensors) return false;
  if (existingProfile >= 0)
    for (uint8_t i = 0; i < recordCount; ++i)
      if (records[i].profileId == existingProfile) return false;
  if (type == MeasurementType::Humidity) temperature = {};
  if (type == MeasurementType::Temperature) humidity = {};
  if (temperature.dp && humidity.dp && temperature.dp == humidity.dp) return false;
  auto sourceValid = [&device](Source source, bool required, bool isTemperature) {
    if (!required) return source.dp == 0 && source.divisor == 0;
    if (!source.dp || (source.divisor != 1 && source.divisor != 10 &&
                       source.divisor != 100)) return false;
    for (uint8_t i = 0; i < device.valueCount; ++i)
      if (device.values[i].dp == source.dp) {
        const float value = static_cast<float>(device.values[i].value) /
                            source.divisor;
        return isTemperature ? (value >= -100 && value <= 100)
                             : (value >= 0 && value <= 100);
      }
    return false;
  };
  if (!sourceValid(temperature, type != MeasurementType::Humidity, true) ||
      !sourceValid(humidity, type != MeasurementType::Temperature, false))
    return false;
  const uint8_t channel = freeChannel(type);
  if (channel == 0xFF) return false;
  const bool newChannel = !channelReserved(channel);
  const uint16_t oldChannelMask = channelMask;
  const uint8_t oldTemperatureMask = temperatureMask;
  const uint8_t oldHumidityMask = humidityMask;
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
  reserveChannel(channel, type);
  portEXIT_CRITICAL(&readingsLock);
  if (!saveConfig()) {
    portENTER_CRITICAL(&readingsLock);
    if (existingProfile < 0) --profileCount;
    profiles[profileId] = oldProfile;
    --recordCount;
    channelMask = oldChannelMask;
    temperatureMask = oldTemperatureMask;
    humidityMask = oldHumidityMask;
    portEXIT_CRITICAL(&readingsLock);
    return false;
  }
  portENTER_CRITICAL(&readingsLock);
  discovered.recognized = true;
  portEXIT_CRITICAL(&readingsLock);
  pairingAllowed = false;
  Zigbee.closeNetwork();
  if (newChannel) {
    restartScheduled = true;
    SuplaDevice.scheduleSoftRestart(2000);
  }
  return true;
}

bool isReady() { return stackStarted && !stackStopped && !restartScheduled; }

bool isPairingOpen() { return isReady() && pairingAllowed; }

bool openPairing() {
  if (!isReady()) return false;
  Zigbee.openNetwork(180);
  pairingUntil = millis() + 180000;
  pairingAllowed = true;
  SUPLA_LOG_INFO("Zigbee pairing open for 180 seconds");
  return true;
}

bool removeDevice(const uint8_t ieee[8], uint8_t sourceEndpoint) {
  if (!ieee || !isReady()) return false;
  const int index = findRecord(ieee, sourceEndpoint);
  if (index < 0) return false;
  SensorRecord previous[kMaxSensors] = {};
  LatestReading previousLatest[kMaxSensors] = {};
  memcpy(previous, records, recordCount * sizeof(SensorRecord));
  memcpy(previousLatest, latest, recordCount * sizeof(LatestReading));
  const uint8_t previousCount = recordCount;
  recordCount = 0;
  for (uint8_t i = 0; i < previousCount; ++i)
    if (memcmp(previous[i].ieee, ieee, 8) != 0) {
      records[recordCount] = previous[i];
      latest[recordCount] = previousLatest[i];
      ++recordCount;
    }
  if (!saveConfig()) {
    memcpy(records, previous, previousCount * sizeof(SensorRecord));
    memcpy(latest, previousLatest, previousCount * sizeof(LatestReading));
    recordCount = previousCount;
    return false;
  }
  for (uint8_t i = 0; i < previousCount; ++i)
    if (memcmp(previous[i].ieee, ieee, 8) == 0) {
      const auto &record = previous[i];
      if (record.measurementType == MeasurementType::Temperature) {
        auto sensor = thermometers[record.channel - BASE_TEMP];
        if (sensor) sensor->setValue(TEMPERATURE_NOT_AVAILABLE);
      } else if (record.measurementType == MeasurementType::Humidity) {
        auto sensor = hygrometers[record.channel - BASE_TEMP_HUMID];
        if (sensor) sensor->setValue(HUMIDITY_NOT_AVAILABLE);
      } else {
        auto sensor = sensors[record.channel - BASE_TEMP_HUMID];
        if (sensor) {
          sensor->setTemp(TEMPERATURE_NOT_AVAILABLE);
          sensor->setHumi(HUMIDITY_NOT_AVAILABLE);
        }
      }
    }
  pairingAllowed = false;
  Zigbee.closeNetwork();
  memcpy(leavingIeee, ieee, sizeof(leavingIeee));
  leavePending = true;
  restartScheduled = true;
  SuplaDevice.scheduleSoftRestart(3000);
  SUPLA_LOG_INFO("Zigbee device removed from %u SUPLA channel(s)",
                 static_cast<unsigned>(previousCount - recordCount));
  return true;
}
}  // namespace ZigbeeBridge

#endif
