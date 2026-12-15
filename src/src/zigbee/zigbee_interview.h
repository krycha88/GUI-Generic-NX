// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_ZIGBEE

#include <stdint.h>
#include "zigbee_capabilities.h"

namespace ZigbeeInterview {
enum class State : uint8_t { Joined, Interviewing, Ready, Partial, Failed, Left };
enum class NetworkState : uint8_t { Joined, Rejoined, Left, Saved };

struct NetworkDevice {
  uint8_t ieee[8];
  uint16_t nwk;
  uint32_t lastSeen;
  uint8_t flags;
  NetworkState state;
  bool transmissionFailed;
  uint32_t transmissionFailedAt;
};

constexpr uint8_t kMaxEndpoints = 3;
constexpr uint8_t kMaxClusters = 8;
constexpr uint8_t kMaxDevices = 16;
constexpr uint8_t kTuyaSignature = 1;

struct Endpoint {
  uint8_t id;
  uint16_t profileId;
  uint16_t deviceId;
  uint8_t inputCount;
  uint8_t outputCount;
  uint16_t input[kMaxClusters];
  uint16_t output[kMaxClusters];
  bool described;
};

struct CapabilityInfo {
  uint8_t endpoint;
  uint8_t candidates;
  uint8_t confirmed;
#ifdef SUPLA_ZIGBEE_GENERIC
  uint8_t genericCandidates;
#endif
};

struct Info {
  uint8_t ieee[8];
  uint16_t nwk;
  State state;
  uint8_t endpointCount;
  uint8_t activeEndpointCount;
  bool truncated;
  char manufacturer[33];
  char model[33];
  uint8_t powerSource;
  bool hasPowerSource;
  bool hasDetails;
  uint32_t durationMs;
  uint8_t capabilityCount;
  uint8_t signature;
  CapabilityInfo capabilities[kMaxEndpoints];
  Endpoint endpoints[kMaxEndpoints];
};

bool onAnnounce(const uint8_t ieee[8], uint16_t nwk, uint8_t flags);
void onReport(const uint8_t ieee[8], uint16_t nwk);
void onTransmissionFailure(const uint8_t ieee[8]);
bool restore(const uint8_t ieee[8], const char *manufacturer,
             const char *model, uint8_t endpointCount, uint8_t signature = 0);
void clear();
bool forget(const uint8_t ieee[8]);
void onLeave(const uint8_t ieee[8]);
uint8_t deviceCount();
bool getNetworkDevice(uint8_t index, NetworkDevice *info);
void onBasicFrame(uint16_t nwk, uint8_t endpoint, uint16_t profile,
                  uint16_t cluster, const uint8_t *data, uint16_t size);
void onBasicAttribute(uint16_t attribute, const uint8_t *value, uint8_t length);
void confirmCapability(const uint8_t ieee[8], uint8_t endpoint, uint8_t capability);
void loop(bool ready);
bool retry(const uint8_t ieee[8]);
void retryOnReport(const uint8_t ieee[8]);
bool get(const uint8_t ieee[8], Info *info);
bool getLastCompleted(uint32_t *generation, Info *info);
uint32_t staticStorageBytes();
}

#endif
