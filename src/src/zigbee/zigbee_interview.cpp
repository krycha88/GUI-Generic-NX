// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "zigbee_interview.h"
#include "zigbee_capabilities.h"
#include "zigbee_tuya.h"

#ifdef SUPLA_ZIGBEE

#include <Arduino.h>
#include <Zigbee.h>
#include <string.h>
#include <supla/log_wrapper.h>

namespace {
constexpr uint8_t kMaxDevices = ZigbeeInterview::kMaxDevices;
constexpr uint32_t kTimeoutMs = 3500;
constexpr uint32_t kReportRetryIntervalMs = 60000;
constexpr uint8_t kMaxAttempts = 3;
enum class Phase : uint8_t { Active, Simple, Basic };

struct Slot {
  ZigbeeInterview::NetworkDevice network;
  ZigbeeInterview::State state;
  uint8_t endpointCount;
  uint8_t activeEndpointCount;
  char manufacturer[33];
  char model[33];
  bool queued;
  uint8_t addressAttempts;
  uint32_t addressRequestedAt;
  uint32_t lastReportRetry;
  uint8_t capabilityCount;
  uint8_t signature;
  ZigbeeInterview::CapabilityInfo capabilities[ZigbeeInterview::kMaxEndpoints];
};
struct Work {
  ZigbeeInterview::Info info;
  uint16_t nwk;
  Phase phase;
  uint8_t endpointIndex;
  uint8_t basicEndpoint;
  uint8_t attempts;
  uint32_t startedAt;
  uint32_t deadline;
  uint32_t token;
  bool waiting;
  bool partial;
  bool basicExpected;
};

Slot slots[kMaxDevices] = {};
uint8_t slotCount = 0;
int8_t active = -1;
Work work = {};
ZigbeeInterview::Info lastDetail = {};
bool hasLastDetail = false;
uint32_t nextToken = 0;
uint32_t completedGeneration = 0;
portMUX_TYPE interviewLock = portMUX_INITIALIZER_UNLOCKED;

int findSlot(const uint8_t ieee[8]) {
  for (uint8_t i = 0; i < slotCount; ++i)
    if (memcmp(slots[i].network.ieee, ieee, 8) == 0) return i;
  return -1;
}

void updateCapabilities(Slot &slot, uint8_t endpoint, uint8_t candidates,
                        uint8_t confirmed) {
  uint8_t index = 0;
  for (; index < slot.capabilityCount; ++index)
    if (slot.capabilities[index].endpoint == endpoint) break;
  if (index == slot.capabilityCount) {
    if (index == ZigbeeInterview::kMaxEndpoints) return;
    slot.capabilities[index] = {};
    slot.capabilities[index].endpoint = endpoint;
    ++slot.capabilityCount;
  }
  slot.capabilities[index].candidates |= candidates;
  slot.capabilities[index].confirmed |= confirmed;
}

void finish() {
  work.info.durationMs = millis() - work.startedAt;
  if (!work.info.manufacturer[0])
    memcpy(work.info.manufacturer, slots[active].manufacturer,
           sizeof(work.info.manufacturer));
  if (!work.info.model[0])
    memcpy(work.info.model, slots[active].model, sizeof(work.info.model));
  work.info.state = work.partial ? ZigbeeInterview::State::Partial
                                 : ZigbeeInterview::State::Ready;
  slots[active].state = work.info.state;
  slots[active].endpointCount = work.info.endpointCount;
  memcpy(slots[active].manufacturer, work.info.manufacturer,
         sizeof(slots[active].manufacturer));
  memcpy(slots[active].model, work.info.model, sizeof(slots[active].model));
#ifdef SUPLA_ZIGBEE_GENERIC
  work.info.capabilityCount = slots[active].capabilityCount;
  memcpy(work.info.capabilities, slots[active].capabilities,
         sizeof(work.info.capabilities));
#endif
  lastDetail = work.info;
  hasLastDetail = true;
  ++completedGeneration;
  active = -1;
}

void afterDescriptors() {
  if (work.basicExpected) {
    work.phase = Phase::Basic;
    work.attempts = 0;
  } else {
    finish();
  }
}

void failedAttempt() {
  work.waiting = false;
  if (work.attempts < kMaxAttempts) return;
  if (work.phase == Phase::Active) {
    work.info.durationMs = millis() - work.startedAt;
    work.info.state = ZigbeeInterview::State::Failed;
    memcpy(work.info.manufacturer, slots[active].manufacturer,
           sizeof(work.info.manufacturer));
    memcpy(work.info.model, slots[active].model, sizeof(work.info.model));
    slots[active].state = work.info.state;
    lastDetail = work.info;
    hasLastDetail = true;
    ++completedGeneration;
    active = -1;
  } else if (work.phase == Phase::Simple) {
    work.partial = true;
    work.attempts = 0;
    if (++work.endpointIndex == work.info.endpointCount) afterDescriptors();
  } else {
    work.partial = true;
    finish();
  }
}

void activeReply(esp_zb_zdp_status_t status, uint8_t count,
                 uint8_t *endpoints, void *context) {
  portENTER_CRITICAL(&interviewLock);
  const uint32_t token = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context));
  if (active >= 0 && work.waiting && work.phase == Phase::Active &&
      work.token == token) {
    if (status == ESP_ZB_ZDP_STATUS_SUCCESS && endpoints && count) {
      slots[active].activeEndpointCount = 0;
      for (uint8_t i = 0; i < count; ++i) {
        if (endpoints[i] > 0 && endpoints[i] <= 240) ++slots[active].activeEndpointCount;
      }
      work.info.endpointCount = count > ZigbeeInterview::kMaxEndpoints
                                    ? ZigbeeInterview::kMaxEndpoints : count;
      work.info.truncated = count > ZigbeeInterview::kMaxEndpoints;
      work.partial = work.info.truncated;
      for (uint8_t i = 0; i < work.info.endpointCount; ++i)
        work.info.endpoints[i].id = endpoints[i];
      work.phase = Phase::Simple;
      work.endpointIndex = 0;
      work.attempts = 0;
      work.waiting = false;
    } else {
      failedAttempt();
    }
  }
  portEXIT_CRITICAL(&interviewLock);
}

void simpleReply(esp_zb_zdp_status_t status,
                 esp_zb_af_simple_desc_1_1_t *descriptor, void *context) {
  portENTER_CRITICAL(&interviewLock);
  const uint32_t token = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context));
  if (active >= 0 && work.waiting && work.phase == Phase::Simple &&
      work.token == token) {
    auto &ep = work.info.endpoints[work.endpointIndex];
    if (status == ESP_ZB_ZDP_STATUS_SUCCESS && descriptor &&
        descriptor->endpoint == ep.id &&
        (descriptor->app_cluster_list ||
         (!descriptor->app_input_cluster_count &&
          !descriptor->app_output_cluster_count))) {
      ep.profileId = descriptor->app_profile_id;
      ep.deviceId = descriptor->app_device_id;
      ep.described = true;
      const uint8_t candidates = ZigbeeCapabilities::candidates(
          descriptor->app_cluster_list, descriptor->app_input_cluster_count);
      if (candidates) updateCapabilities(slots[active], ep.id, candidates, 0);
#ifdef SUPLA_ZIGBEE_GENERIC
      if (ep.profileId == ESP_ZB_AF_HA_PROFILE_ID) {
        const uint8_t generic = ZigbeeCapabilities::genericCandidates(
            descriptor->app_cluster_list, descriptor->app_input_cluster_count);
        if (generic) {
          updateCapabilities(slots[active], ep.id, 0, 0);
          for (uint8_t i = 0; i < slots[active].capabilityCount; ++i)
            if (slots[active].capabilities[i].endpoint == ep.id)
              slots[active].capabilities[i].genericCandidates |= generic;
        }
      }
#endif
      for (uint8_t i = 0; i < descriptor->app_input_cluster_count; ++i)
        if (descriptor->app_cluster_list[i] == ZigbeeTuya::kCluster) {
          slots[active].signature |= ZigbeeInterview::kTuyaSignature;
          work.info.signature |= ZigbeeInterview::kTuyaSignature;
        }
      if (!work.basicExpected)
        for (uint8_t i = 0; i < descriptor->app_input_cluster_count; ++i)
          if (descriptor->app_cluster_list[i] == ESP_ZB_ZCL_CLUSTER_ID_BASIC) {
            work.basicEndpoint = ep.id;
            work.basicExpected = true;
            break;
          }
      ep.inputCount = descriptor->app_input_cluster_count > ZigbeeInterview::kMaxClusters
                          ? ZigbeeInterview::kMaxClusters : descriptor->app_input_cluster_count;
      ep.outputCount = descriptor->app_output_cluster_count > ZigbeeInterview::kMaxClusters
                           ? ZigbeeInterview::kMaxClusters : descriptor->app_output_cluster_count;
      if (ep.inputCount != descriptor->app_input_cluster_count ||
          ep.outputCount != descriptor->app_output_cluster_count) {
        work.info.truncated = true;
        work.partial = true;
      }
      for (uint8_t i = 0; i < ep.inputCount; ++i)
        ep.input[i] = descriptor->app_cluster_list[i];
      for (uint8_t i = 0; i < ep.outputCount; ++i)
        ep.output[i] = descriptor->app_cluster_list[descriptor->app_input_cluster_count + i];
      work.waiting = false;
      work.attempts = 0;
      if (++work.endpointIndex == work.info.endpointCount) afterDescriptors();
    } else {
      failedAttempt();
    }
  }
  portEXIT_CRITICAL(&interviewLock);
}

void copyZclString(char target[33], const uint8_t *value, uint8_t length) {
  if (length > 32) return;
  for (uint8_t i = 0; i < length; ++i) {
    const char c = static_cast<char>(value[i]);
    target[i] = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
                (c >= 'a' && c <= 'z') || c == '_' || c == '-' ||
                c == '.' || c == ' ' ? c : '?';
  }
  target[length] = 0;
}
}  // namespace

namespace ZigbeeInterview {
bool restore(const uint8_t ieee[8], const char *manufacturer,
             const char *model, uint8_t endpointCount, uint8_t signature) {
  if (!ieee || !manufacturer || !model || endpointCount > kMaxEndpoints ||
      signature > 0x0F)
    return false;
  portENTER_CRITICAL(&interviewLock);
  if (slotCount == kMaxDevices || findSlot(ieee) >= 0) {
    portEXIT_CRITICAL(&interviewLock);
    return false;
  }
  Slot &slot = slots[slotCount++];
  slot = {};
  memcpy(slot.network.ieee, ieee, 8);
  slot.network.nwk = 0xFFFF;
  slot.network.state = NetworkState::Saved;
  slot.state = State::Joined;
  slot.endpointCount = endpointCount;
  slot.signature = signature;
  strncpy(slot.manufacturer, manufacturer, sizeof(slot.manufacturer) - 1);
  strncpy(slot.model, model, sizeof(slot.model) - 1);
  portEXIT_CRITICAL(&interviewLock);
  return true;
}

void clear() {
  portENTER_CRITICAL(&interviewLock);
  slotCount = 0;
  active = -1;
  hasLastDetail = false;
  portEXIT_CRITICAL(&interviewLock);
}

bool forget(const uint8_t ieee[8]) {
  if (!ieee) return false;
  portENTER_CRITICAL(&interviewLock);
  const int index = findSlot(ieee);
  if (index < 0) {
    portEXIT_CRITICAL(&interviewLock);
    return false;
  }
  if (index == active) active = -1;
  else if (active > index) --active;
  for (uint8_t i = index; i + 1 < slotCount; ++i) slots[i] = slots[i + 1];
  slots[--slotCount] = {};
  if (hasLastDetail && memcmp(lastDetail.ieee, ieee, 8) == 0)
    hasLastDetail = false;
  portEXIT_CRITICAL(&interviewLock);
  return true;
}

bool onAnnounce(const uint8_t ieee[8], uint16_t nwk, uint8_t flags) {
  portENTER_CRITICAL(&interviewLock);
  int index = findSlot(ieee);
  if (index < 0) {
    if (slotCount == kMaxDevices) {
      portEXIT_CRITICAL(&interviewLock);
      return false;
    }
    index = slotCount++;
    slots[index] = {};
    memcpy(slots[index].network.ieee, ieee, 8);
  }
  const bool changedAddress = slots[index].network.nwk != nwk;
  const bool rejoin = slots[index].network.nwk != 0 ||
                      slots[index].network.state == NetworkState::Left;
  slots[index].network.nwk = nwk;
  slots[index].network.flags = flags;
  slots[index].network.lastSeen = millis();
  slots[index].network.state = rejoin ? NetworkState::Rejoined : NetworkState::Joined;
  if (index == active && changedAddress) active = -1;
  if (index != active && (slots[index].state != State::Ready || changedAddress)) {
    slots[index].state = State::Joined;
    slots[index].queued = true;
  }
  portEXIT_CRITICAL(&interviewLock);
  return true;
}

void onReport(const uint8_t ieee[8], uint16_t nwk) {
  if (!ieee || nwk == 0xFFFF) return;
  portENTER_CRITICAL(&interviewLock);
  const int index = findSlot(ieee);
  if (index >= 0 && slots[index].network.state != NetworkState::Left) {
    const bool restored = slots[index].network.state == NetworkState::Saved;
    const bool changedAddress = slots[index].network.nwk != nwk;
    slots[index].network.nwk = nwk;
    slots[index].network.lastSeen = millis();
    slots[index].network.transmissionFailed = false;
    if (restored || changedAddress) {
      slots[index].network.state = NetworkState::Rejoined;
      if (index == active && changedAddress) active = -1;
      if (!restored && index != active) {
        slots[index].state = State::Joined;
        slots[index].queued = true;
      }
    }
  }
  portEXIT_CRITICAL(&interviewLock);
}

void onTransmissionFailure(const uint8_t ieee[8]) {
  if (!ieee) return;
  portENTER_CRITICAL(&interviewLock);
  const int index = findSlot(ieee);
  if (index >= 0 && !slots[index].network.transmissionFailed) {
    slots[index].network.transmissionFailedAt = millis();
    slots[index].network.transmissionFailed = true;
  }
  portEXIT_CRITICAL(&interviewLock);
}

void onLeave(const uint8_t ieee[8]) {
  portENTER_CRITICAL(&interviewLock);
  const int index = findSlot(ieee);
  if (index >= 0) {
    slots[index].network.state = NetworkState::Left;
    slots[index].network.lastSeen = millis();
    slots[index].state = State::Left;
    slots[index].queued = false;
    if (index == active) active = -1;
  }
  portEXIT_CRITICAL(&interviewLock);
}

uint8_t deviceCount() {
  portENTER_CRITICAL(&interviewLock);
  const uint8_t count = slotCount;
  portEXIT_CRITICAL(&interviewLock);
  return count;
}

bool getNetworkDevice(uint8_t index, NetworkDevice *info) {
  if (!info) return false;
  portENTER_CRITICAL(&interviewLock);
  const bool valid = index < slotCount;
  if (valid) *info = slots[index].network;
  portEXIT_CRITICAL(&interviewLock);
  return valid;
}

bool retry(const uint8_t ieee[8]) {
  portENTER_CRITICAL(&interviewLock);
  const int index = findSlot(ieee);
  const bool accepted = index >= 0 && slots[index].state != State::Left &&
                        slots[index].network.state != NetworkState::Saved &&
                        index != active;
  if (accepted) {
    slots[index].state = State::Joined;
    slots[index].queued = true;
  }
  portEXIT_CRITICAL(&interviewLock);
  return accepted;
}

void retryOnReport(const uint8_t ieee[8]) {
  portENTER_CRITICAL(&interviewLock);
  const int index = findSlot(ieee);
  if (index >= 0 && index != active && !slots[index].queued &&
      (slots[index].state == State::Partial ||
       slots[index].state == State::Failed) &&
      (!slots[index].lastReportRetry ||
       millis() - slots[index].lastReportRetry >= kReportRetryIntervalMs)) {
    slots[index].lastReportRetry = millis();
    slots[index].state = State::Joined;
    slots[index].queued = true;
  }
  portEXIT_CRITICAL(&interviewLock);
}

bool get(const uint8_t ieee[8], Info *info) {
  if (!info) return false;
  portENTER_CRITICAL(&interviewLock);
  const int index = findSlot(ieee);
  if (index >= 0) {
    *info = {};
    memcpy(info->ieee, ieee, 8);
    info->state = slots[index].state;
    info->endpointCount = slots[index].endpointCount;
    memcpy(info->manufacturer, slots[index].manufacturer,
           sizeof(info->manufacturer));
    memcpy(info->model, slots[index].model, sizeof(info->model));
    if (index == active) {
      *info = work.info;
      info->hasDetails = true;
    } else if (hasLastDetail && memcmp(lastDetail.ieee, ieee, 8) == 0) {
      *info = lastDetail;
      info->hasDetails = true;
    }
    info->state = slots[index].state;
    info->activeEndpointCount = slots[index].activeEndpointCount;
    info->capabilityCount = slots[index].capabilityCount;
    info->signature = slots[index].signature;
    memcpy(info->capabilities, slots[index].capabilities,
           sizeof(info->capabilities));
  }
  portEXIT_CRITICAL(&interviewLock);
  return index >= 0;
}

void confirmCapability(const uint8_t ieee[8], uint8_t endpoint,
                       uint8_t capability) {
  if (!ieee || !endpoint || !capability) return;
  portENTER_CRITICAL(&interviewLock);
  const int index = findSlot(ieee);
  if (index >= 0)
    updateCapabilities(slots[index], endpoint, capability, capability);
  portEXIT_CRITICAL(&interviewLock);
}

bool getLastCompleted(uint32_t *generation, Info *info) {
  if (!generation || !info) return false;
  portENTER_CRITICAL(&interviewLock);
  const bool available = hasLastDetail && completedGeneration != *generation;
  if (available) {
    *generation = completedGeneration;
    *info = lastDetail;
  }
  portEXIT_CRITICAL(&interviewLock);
  return available;
}

uint32_t staticStorageBytes() {
  return sizeof(slots) + sizeof(work) + sizeof(lastDetail);
}

void onBasicAttribute(uint16_t attribute, const uint8_t *value, uint8_t length) {
  if (!value || length > 32) return;
  portENTER_CRITICAL(&interviewLock);
  if (active >= 0 && work.waiting && work.phase == Phase::Basic) {
    if (attribute == ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID)
      copyZclString(work.info.manufacturer, value, length);
    else if (attribute == ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID)
      copyZclString(work.info.model, value, length);
    if (work.info.manufacturer[0] && work.info.model[0]) {
      work.waiting = false;
      finish();
    }
  }
  portEXIT_CRITICAL(&interviewLock);
}

void onBasicFrame(uint16_t nwk, uint8_t endpoint, uint16_t profile,
                  uint16_t cluster, const uint8_t *data, uint16_t size) {
  if (!data || size < 4 || cluster != ESP_ZB_ZCL_CLUSTER_ID_BASIC ||
      profile != ESP_ZB_AF_HA_PROFILE_ID) return;
  const uint8_t header = (data[0] & 0x04) ? 5 : 3;
  if (size < header || (data[0] & 0x03) != 0 || data[header - 1] != 0x01)
    return;
  portENTER_CRITICAL(&interviewLock);
  if (active < 0 || !work.waiting || work.phase != Phase::Basic ||
      nwk != work.nwk || endpoint != work.basicEndpoint) {
    portEXIT_CRITICAL(&interviewLock);
    return;
  }
  for (uint16_t offset = header; offset + 4 <= size;) {
    const uint16_t attribute = data[offset] | (static_cast<uint16_t>(data[offset + 1]) << 8);
    const uint8_t status = data[offset + 2];
    offset += 3;
    if (status != 0) continue;
    if (offset >= size) break;
    const uint8_t type = data[offset++];
    if (type == 0x42) {
      if (offset >= size) break;
      const uint8_t length = data[offset++];
      if (length > size - offset) break;
      if (attribute == ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID)
        copyZclString(work.info.manufacturer, data + offset, length);
      else if (attribute == ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID)
        copyZclString(work.info.model, data + offset, length);
      offset += length;
    } else if (type == 0x30 && offset < size) {
      if (attribute == ESP_ZB_ZCL_ATTR_BASIC_POWER_SOURCE_ID) {
        work.info.powerSource = data[offset];
        work.info.hasPowerSource = true;
      }
      ++offset;
    } else {
      break;
    }
  }
  if (work.info.manufacturer[0] && work.info.model[0]) {
    work.waiting = false;
    finish();
  }
  portEXIT_CRITICAL(&interviewLock);
}

void loop(bool ready) {
  if (!ready) return;
  uint8_t addressIeee[8] = {};
  bool resolveAddress = false;
  portENTER_CRITICAL(&interviewLock);
  for (uint8_t i = 0; i < slotCount; ++i)
    if (slots[i].network.state == NetworkState::Saved &&
        slots[i].addressAttempts < kMaxAttempts &&
        (!slots[i].addressAttempts || millis() - slots[i].addressRequestedAt >= kReportRetryIntervalMs)) {
      memcpy(addressIeee, slots[i].network.ieee, sizeof(addressIeee));
      resolveAddress = true;
      break;
    }
  portEXIT_CRITICAL(&interviewLock);
  if (resolveAddress && esp_zb_lock_acquire(0)) {
    portENTER_CRITICAL(&interviewLock);
    const int index = findSlot(addressIeee);
    if (index >= 0) {
      ++slots[index].addressAttempts;
      slots[index].addressRequestedAt = millis();
    }
    portEXIT_CRITICAL(&interviewLock);
    const uint16_t nwk = esp_zb_address_short_by_ieee(addressIeee);
    SUPLA_LOG_INFO("Zigbee address recovery: IEEE=%02X%02X%02X%02X%02X%02X%02X%02X cached NWK=0x%04X",
                    addressIeee[7], addressIeee[6], addressIeee[5], addressIeee[4],
                    addressIeee[3], addressIeee[2], addressIeee[1], addressIeee[0], nwk);
    if (nwk < 0xFFF8) onReport(addressIeee, nwk);
    else {
      esp_zb_zdo_nwk_addr_req_param_t request = {};
      request.dst_nwk_addr = 0xFFFD;
      memcpy(request.ieee_addr_of_interest, addressIeee, sizeof(addressIeee));
      esp_zb_zdo_nwk_addr_req(&request,
          [](esp_zb_zdp_status_t status, esp_zb_zdo_nwk_addr_rsp_t *response, void *) {
            if (status == ESP_ZB_ZDP_STATUS_SUCCESS && response && response->nwk_addr < 0xFFF8)
              ZigbeeInterview::onReport(response->ieee_addr, response->nwk_addr);
            else
              SUPLA_LOG_WARNING("Zigbee address recovery response: status=0x%02X valid=%u",
                                static_cast<unsigned>(status), response && response->nwk_addr < 0xFFF8);
          }, nullptr);
    }
    esp_zb_lock_release();
  }
  portENTER_CRITICAL(&interviewLock);
  if (active < 0) {
    for (uint8_t i = 0; i < slotCount; ++i)
      if (slots[i].queued) {
        active = i;
        slots[i].queued = false;
        slots[i].state = State::Interviewing;
        slots[i].capabilityCount = 0;
        memset(slots[i].capabilities, 0, sizeof(slots[i].capabilities));
        work = {};
        work.startedAt = millis();
        memcpy(work.info.ieee, slots[i].network.ieee, 8);
        memcpy(work.info.manufacturer, slots[i].manufacturer,
               sizeof(work.info.manufacturer));
        memcpy(work.info.model, slots[i].model, sizeof(work.info.model));
        work.info.signature = slots[i].signature;
        work.info.state = State::Interviewing;
        work.nwk = slots[i].network.nwk;
        work.info.nwk = slots[i].network.nwk;
        work.phase = Phase::Active;
        break;
      }
  }
  if (active < 0) {
    portEXIT_CRITICAL(&interviewLock);
    return;
  }
  if (work.waiting) {
    if (static_cast<int32_t>(millis() - work.deadline) >= 0) failedAttempt();
    portEXIT_CRITICAL(&interviewLock);
    return;
  }
  if (active < 0) {
    portEXIT_CRITICAL(&interviewLock);
    return;
  }
  const Phase phase = work.phase;
  const uint16_t nwk = work.nwk;
  const uint8_t endpoint = phase == Phase::Simple
                               ? work.info.endpoints[work.endpointIndex].id
                               : work.basicEndpoint;
  portEXIT_CRITICAL(&interviewLock);
  if (!esp_zb_lock_acquire(0)) return;
  portENTER_CRITICAL(&interviewLock);
  if (active < 0 || work.waiting || work.phase != phase || work.nwk != nwk) {
    portEXIT_CRITICAL(&interviewLock);
    esp_zb_lock_release();
    return;
  }
  work.waiting = true;
  work.deadline = millis() + kTimeoutMs;
  ++work.attempts;
  work.token = ++nextToken;
  const uint32_t token = work.token;
  portEXIT_CRITICAL(&interviewLock);
  void *context = reinterpret_cast<void *>(static_cast<uintptr_t>(token));
  if (phase == Phase::Active) {
    esp_zb_zdo_active_ep_req_param_t request = {};
    request.addr_of_interest = nwk;
    esp_zb_zdo_active_ep_req(&request, activeReply, context);
  } else if (phase == Phase::Simple) {
    esp_zb_zdo_simple_desc_req_param_t request = {};
    request.addr_of_interest = nwk;
    request.endpoint = endpoint;
    esp_zb_zdo_simple_desc_req(&request, simpleReply, context);
  } else {
    uint16_t attributes[] = {
        ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID,
        ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID,
        ESP_ZB_ZCL_ATTR_BASIC_POWER_SOURCE_ID};
    esp_zb_zcl_read_attr_cmd_t request = {};
    request.address_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT;
    request.zcl_basic_cmd.src_endpoint = 2;
    request.zcl_basic_cmd.dst_endpoint = endpoint;
    request.zcl_basic_cmd.dst_addr_u.addr_short = nwk;
    request.clusterID = ESP_ZB_ZCL_CLUSTER_ID_BASIC;
    request.attr_number = 3;
    request.attr_field = attributes;
    esp_zb_zcl_read_attr_cmd_req(&request);
  }
  esp_zb_lock_release();
}
}  // namespace ZigbeeInterview

#endif
