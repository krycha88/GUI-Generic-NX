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
#include <supla/log_wrapper.h>
#include <supla/network/network.h>
#include <supla/sensor/virtual_therm_hygro_meter.h>
#include <supla/storage/storage.h>

#include "../device/device_config.h"

#include <cmath>

bool zb_apsde_data_indication_handler(esp_zb_apsde_data_ind_t frame);

namespace {
constexpr uint16_t kTuyaCluster = 0xEF00;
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
constexpr char kSensorsKey[] = "zbTh";
constexpr uint8_t kStorageVersion = 2;
constexpr uint8_t kMaxSensors = 16;
struct SensorRecord {
  uint8_t ieee[8];
  uint8_t endpoint;
  uint8_t channel;
};
static_assert(sizeof(SensorRecord) == 10, "Invalid Zigbee sensor record size");
struct PendingReading {
  uint8_t ieee[8];
  uint8_t endpoint;
  float temperature;
  float humidity;
  bool hasTemperature;
  bool hasHumidity;
  bool occupied;
};
SensorRecord records[kMaxSensors] = {};
Supla::Sensor::VirtualThermHygroMeter *sensors[kMaxSensors] = {};
PendingReading pending[kMaxSensors] = {};
uint8_t recordCount = 0;
uint16_t channelMask = 0;
portMUX_TYPE readingsLock = portMUX_INITIALIZER_UNLOCKED;
ZigbeeBridge::DiscoveredDevice discovered = {};
uint16_t discoveredShortAddress = 0xFFFF;
bool discoveryPresent = false;
bool discoveryQueryPending = false;
bool tuyaQueryPending = false;
uint8_t tuyaDevices[kMaxSensors][8] = {};
uint8_t tuyaDeviceCount = 0;
bool stackStarted = false;
bool stackStopped = false;
bool stackAttempted = false;
bool restartScheduled = false;
bool pairingAllowed = false;
uint32_t pairingUntil = 0;
bool leavePending = false;
uint8_t leavingIeee[8] = {};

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
  discovered = {};
  memcpy(discovered.ieee, ieee, sizeof(ieee));
  discovered.endpoint = sourceEndpoint;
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
    if (strcmp(discovered.manufacturer, "_TZE200_vvmbj46n") == 0 &&
        strcmp(discovered.model, "TS0601") == 0) {
      bool known = false;
      for (uint8_t i = 0; i < tuyaDeviceCount; ++i)
        if (memcmp(tuyaDevices[i], discovered.ieee, 8) == 0) known = true;
      if (!known && tuyaDeviceCount < kMaxSensors)
        memcpy(tuyaDevices[tuyaDeviceCount++], discovered.ieee, 8);
      tuyaQueryPending = true;
    }
  }
  portEXIT_CRITICAL(&readingsLock);
}

void leaveCallback(esp_zb_zdp_status_t status, void *) {
  if (status != ESP_ZB_ZDP_STATUS_SUCCESS)
    SUPLA_LOG_WARNING("Zigbee device leave request failed: %u",
                      static_cast<unsigned>(status));
}

bool channelUsed(uint8_t number) {
  for (auto element = Supla::Element::begin(); element; element = element->next()) {
    if ((element->getChannel() && element->getChannel()->getChannelNumber() == number) ||
        (element->getSecondaryChannel() &&
         element->getSecondaryChannel()->getChannelNumber() == number))
      return true;
  }
  return false;
}

uint8_t freeChannel() {
  for (uint8_t offset = 0; offset < kMaxSensors; ++offset) {
    const uint8_t candidate = BASE_TEMP_HUMID + offset;
    if (candidate >= SUPLA_CHANNELMAXCOUNT) continue;
    bool reserved = false;
    for (uint8_t i = 0; i < recordCount; ++i)
      if (records[i].channel == candidate) reserved = true;
    if (!reserved && (channelMask & (1u << offset)) && sensors[offset])
      return candidate;
  }
  for (uint8_t offset = 0; offset < kMaxSensors; ++offset) {
    const uint8_t candidate = BASE_TEMP_HUMID + offset;
    if (candidate >= SUPLA_CHANNELMAXCOUNT ||
        (channelMask & (1u << offset)) || channelUsed(candidate))
      continue;
    return candidate;
  }
  return 0xFF;
}

void loadRecords() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return;
  uint8_t data[4 + kMaxSensors * sizeof(SensorRecord)] = {};
  const int size = cfg->getBlobSize(kSensorsKey);
  if (size < 2 || size > static_cast<int>(sizeof(data)) ||
      !cfg->getBlob(kSensorsKey, reinterpret_cast<char *>(data), size) ||
      (data[0] != 1 && data[0] != kStorageVersion) || data[1] > kMaxSensors)
    return;
  const uint8_t headerSize = data[0] == 1 ? 2 : 4;
  if (size != headerSize + data[1] * static_cast<int>(sizeof(SensorRecord)))
    return;
  if (headerSize == 4)
    channelMask = data[2] | (static_cast<uint16_t>(data[3]) << 8);
  const auto stored = reinterpret_cast<const SensorRecord *>(data + headerSize);
  for (uint8_t i = 0; i < data[1]; ++i) {
    const auto &record = stored[i];
    if (record.endpoint == 0 || record.channel < BASE_TEMP_HUMID ||
        record.channel >= BASE_TEMP_HUMID + kMaxSensors ||
        channelUsed(record.channel))
      continue;
    bool duplicate = false;
    for (uint8_t j = 0; j < recordCount; ++j)
      if (records[j].channel == record.channel ||
          (records[j].endpoint == record.endpoint &&
           memcmp(records[j].ieee, record.ieee, sizeof(record.ieee)) == 0))
        duplicate = true;
    if (!duplicate) {
      records[recordCount++] = record;
      channelMask |= 1u << (record.channel - BASE_TEMP_HUMID);
    }
  }
}

bool saveRecords() {
  auto cfg = Supla::Storage::ConfigInstance();
  if (!cfg) return false;
  uint8_t data[4 + kMaxSensors * sizeof(SensorRecord)] = {};
  data[0] = kStorageVersion;
  data[1] = recordCount;
  data[2] = channelMask & 0xFF;
  data[3] = channelMask >> 8;
  memcpy(data + 4, records, recordCount * sizeof(SensorRecord));
  if (!cfg->setBlob(kSensorsKey, reinterpret_cast<const char *>(data),
                    4 + recordCount * sizeof(SensorRecord)))
    return false;
  cfg->commit();
  return true;
}

int findRecord(const uint8_t ieee[8], uint8_t sourceEndpoint) {
  for (uint8_t i = 0; i < recordCount; ++i)
    if (records[i].endpoint == sourceEndpoint &&
        memcmp(records[i].ieee, ieee, 8) == 0)
      return i;
  return -1;
}

void queueReading(float value, bool isTemperature, uint8_t sourceEndpoint,
                  esp_zb_zcl_addr_t source) {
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
  bool known = false;
  portENTER_CRITICAL(&readingsLock);
  for (uint8_t i = 0; i < tuyaDeviceCount; ++i)
    if (memcmp(tuyaDevices[i], ieee, sizeof(ieee)) == 0) known = true;
  portEXIT_CRITICAL(&readingsLock);
  if (!known) return false;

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
    if (type == 0x02 && length == 4 && (dp == 1 || dp == 2)) {
      const uint32_t raw = (static_cast<uint32_t>(data[offset]) << 24) |
                           (static_cast<uint32_t>(data[offset + 1]) << 16) |
                           (static_cast<uint32_t>(data[offset + 2]) << 8) |
                           data[offset + 3];
      const float value = dp == 1 ? static_cast<int32_t>(raw) / 10.0f
                                  : static_cast<float>(raw);
      esp_zb_zcl_addr_t source = {};
      source.addr_type = ESP_ZB_ZCL_ADDR_TYPE_SHORT;
      source.u.short_addr = frame.src_short_addr;
      queueReading(value, dp == 1, frame.src_endpoint, source);
    }
    offset += length;
  }
  return true;
}

bool apsHandler(esp_zb_apsde_data_ind_t frame) {
  if (receiveTuya(frame)) return true;
  return zb_apsde_data_indication_handler(frame);
}
}  // namespace

namespace ZigbeeBridge {
void begin() {
  loadRecords();
  if (channelMask == 0) {
    const uint8_t channel = freeChannel();
    if (channel != 0xFF) channelMask |= 1u << (channel - BASE_TEMP_HUMID);
  }
  for (uint8_t offset = 0; offset < kMaxSensors; ++offset) {
    if (!(channelMask & (1u << offset))) continue;
    const uint8_t channel = BASE_TEMP_HUMID + offset;
    if (channelUsed(channel)) {
      SUPLA_LOG_WARNING("Zigbee channel %u already in use", channel);
      continue;
    }
    sensors[offset] = new Supla::Sensor::VirtualThermHygroMeter;
    sensors[offset]->getChannel()->setChannelNumber(channel);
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
  if (index < 0) {
    if (!pairingAllowed) return;
    if (recordCount >= kMaxSensors) {
      SUPLA_LOG_WARNING("Zigbee sensor limit reached");
      return;
    }
    const uint8_t channel = freeChannel();
    if (channel == 0xFF) {
      SUPLA_LOG_WARNING("No free SUPLA channel for Zigbee sensor");
      return;
    }
    const bool newChannel = !(channelMask & (1u << (channel - BASE_TEMP_HUMID)));
    channelMask |= 1u << (channel - BASE_TEMP_HUMID);
    index = recordCount++;
    memcpy(records[index].ieee, reading.ieee, sizeof(reading.ieee));
    records[index].endpoint = reading.endpoint;
    records[index].channel = channel;
    if (!saveRecords()) {
      --recordCount;
      if (newChannel) channelMask &= ~(1u << (channel - BASE_TEMP_HUMID));
      SUPLA_LOG_ERROR("Could not save Zigbee sensor mapping");
      return;
    }
    SUPLA_LOG_INFO("Zigbee sensor assigned to SUPLA channel %u", channel);
    pairingAllowed = false;
    Zigbee.closeNetwork();
    if (newChannel) {
      restartScheduled = true;
      SuplaDevice.scheduleSoftRestart(2000);
    }
  }
  auto sensor = sensors[records[index].channel - BASE_TEMP_HUMID];
  if (sensor) {
    if (reading.hasTemperature) sensor->setTemp(reading.temperature);
    if (reading.hasHumidity) sensor->setHumi(reading.humidity);
  }
}

uint8_t deviceCount() { return recordCount; }

bool getDevice(uint8_t index, DeviceInfo *info) {
  if (!info || index >= recordCount) return false;
  memcpy(info->ieee, records[index].ieee, sizeof(info->ieee));
  info->endpoint = records[index].endpoint;
  info->channel = records[index].channel;
  return true;
}

bool getDiscoveredDevice(DiscoveredDevice *info) {
  if (!info) return false;
  portENTER_CRITICAL(&readingsLock);
  const bool present = discoveryPresent;
  if (present) *info = discovered;
  portEXIT_CRITICAL(&readingsLock);
  return present;
}

bool isReady() { return stackStarted && !stackStopped && !restartScheduled; }

bool isPairingOpen() { return isReady() && pairingAllowed; }

bool openPairing() {
  if (!isReady() || recordCount >= kMaxSensors || freeChannel() == 0xFF)
    return false;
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
  memcpy(previous, records, recordCount * sizeof(SensorRecord));
  const uint8_t previousCount = recordCount;
  recordCount = 0;
  for (uint8_t i = 0; i < previousCount; ++i)
    if (memcmp(previous[i].ieee, ieee, 8) != 0)
      records[recordCount++] = previous[i];
  if (!saveRecords()) {
    memcpy(records, previous, previousCount * sizeof(SensorRecord));
    recordCount = previousCount;
    return false;
  }
  for (uint8_t i = 0; i < previousCount; ++i)
    if (memcmp(previous[i].ieee, ieee, 8) == 0) {
      auto sensor = sensors[previous[i].channel - BASE_TEMP_HUMID];
      if (sensor) {
        sensor->setTemp(TEMPERATURE_NOT_AVAILABLE);
        sensor->setHumi(HUMIDITY_NOT_AVAILABLE);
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
