// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_ZIGBEE

#include <stddef.h>
#include <stdint.h>
#include "zigbee_interview.h"

namespace Supla { class LocalAction; }

namespace ZigbeeBridge {
enum class MeasurementType : uint8_t {
  Temperature = 1,
  TemperatureHumidity = 2,
  Humidity = 3,
  VirtualBinary = 4,
  ActionTrigger = 5,
  Kpop = 6,
  Relay = 7,
  ElectricityMeter = 8,
  Lighting = 9,
  IasTamper = 10,
};
struct Source {
  uint8_t dp;
  uint8_t divisor;
};
struct RawDp {
  uint8_t dp;
  uint8_t datatype;
  int32_t value;
};
struct RawZcl {
  uint16_t cluster;
  uint16_t attribute;
  uint8_t datatype;
  int32_t value;
};
struct MeteringDiagnostic {
  uint64_t raw;
  uint8_t bytes[32];
  uint16_t length;
  uint16_t cluster;
  uint16_t attribute;
  uint8_t datatype;
  uint8_t status;
};
bool requestMeteringDiagnostics(const uint8_t ieee[8], uint8_t endpoint,
                               uint16_t cluster = 0xFFFF, uint16_t attribute = 0,
                               bool automatic = false);
bool getMeteringDiagnostic(const uint8_t ieee[8], uint8_t endpoint,
                          uint8_t index, MeteringDiagnostic *value);
enum class MappingOrigin : uint8_t {
  StandardZcl,
  UserProfile,
  BuiltinDefinition,
};
enum class LocalCommand : uint8_t { None, TurnOn, TurnOff, Toggle };
struct LocalBinding {
  uint8_t targetChannel;
  LocalCommand command;
};
struct DeviceInfo {
  uint8_t ieee[8];
  uint8_t endpoint;
  uint8_t channel;
  MeasurementType measurementType;
  float temperature;
  float humidity;
  bool hasTemperature;
  bool hasHumidity;
  bool binary;
  bool hasBinary;
  double kpop;
  bool hasKpop;
  uint8_t kpopUnit;
  uint16_t binaryFunction;
  uint8_t batteryLevel;
  bool hasBattery;
  MappingOrigin mappingOrigin;
  Source temperatureSource;
  Source humiditySource;
  uint8_t batteryDp;
  uint8_t binaryDp;
  Source kpopSource;
  uint16_t kpopCluster;
  uint16_t kpopAttribute;
  uint8_t requiredSignature;
  LocalBinding localBindings[3];
  double meterValues[4];
  uint8_t meterValuesPresent;
};
using NetworkState = ZigbeeInterview::NetworkState;
using NetworkDevice = ZigbeeInterview::NetworkDevice;
struct DiscoveredDevice {
  bool invalidBattery;
  uint8_t ieee[8];
  uint8_t endpoint;
  char manufacturer[33];
  char model[33];
  RawDp values[12];
  uint8_t valueCount;
  struct {
    uint8_t frame[256];
    uint16_t length;
    uint16_t capturedLength;
    uint16_t decodedCount;
    uint8_t sourceEndpoint;
    uint8_t destinationEndpoint;
    const char *result;
  } tuyaDiagnostic;
  RawZcl zclValues[8];
  uint8_t zclValueCount;
  bool recognized;
  bool hasExternalTamper;
  bool externalTamper;
  bool profileAddsTamper;
  bool addedToSupla;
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

struct LastCommand {
  uint8_t ieee[8];
  uint16_t nwk;
  uint16_t cluster;
  uint8_t endpoint;
  uint8_t sequence;
  uint8_t command;
  uint16_t payloadLength;
  uint8_t payload[24];
  uint8_t capturedLength;
  uint32_t serial;
};
struct ButtonSignature {
  uint8_t endpoint;
  uint16_t cluster;
  uint8_t command;
  uint8_t length;
  uint8_t payload[24];
  bool enabled;
};
struct PhysicalButtonIdentity {
  bool known;
  uint8_t value;
};
constexpr uint8_t kMaxActionTriggerButtons = 16;
constexpr uint8_t kMaxTuyaPresetButtons = 6;
bool validTuyaButtonMapping(const char *mapping, uint8_t buttonCount);

struct ButtonConfiguration {
  ButtonSignature signatures[3];
};
struct ButtonProfile {
  char manufacturer[33];
  char model[33];
  uint8_t buttonCount;
  ButtonConfiguration buttons[kMaxActionTriggerButtons];
};
constexpr size_t kMaxButtonProfileBytes = 4 + 64 + kMaxActionTriggerButtons * (2 + 3 * (4 + 24));
size_t encodeButtonProfile(const ButtonProfile &profile, uint8_t *data, size_t size);
bool decodeButtonProfile(uint8_t *data, size_t size, ButtonProfile *profile);
bool getButtonProfile(uint8_t index, ButtonProfile *profile);
bool saveButtonProfile(const ButtonProfile &profile);
constexpr size_t kMaxPortableProfileBytes = 8192;
size_t exportPortableProfiles(uint8_t *data, size_t capacity);
size_t previewPortableProfiles(uint8_t *data, size_t capacity);
bool importPortableProfiles(uint8_t *data, size_t size);
bool importPortableProfilesJson(const char *json);
constexpr size_t kMaxPortableProfileJsonBytes = 32768;

bool captureButtonProfile(const uint8_t ieee[8], ButtonProfile *profile);
bool suggestButtonProfile(const DiscoveredDevice &device, ButtonProfile *profile);

bool getLastCommand(LastCommand *command);
bool getDeviceLastCommand(const uint8_t ieee[8], LastCommand *command);
#ifdef SUPLA_ZIGBEE_GENERIC
enum class GenericAction : uint8_t { Press, DoublePress, LongPress, Release, Unknown };
struct ObservedEvent {
  LastCommand fingerprint;
  uint16_t count;
  GenericAction action;
  uint32_t lastReceived;
};
constexpr uint8_t kObservedEvents = 4;
bool beginButtonLearning(const uint8_t ieee[8], uint8_t action, uint8_t endpoint);
void endButtonLearning();
bool confirmButtonCandidate(uint32_t serial);
bool getButtonEvidence(const uint8_t ieee[8], uint8_t endpoint, LastCommand *command);
bool getButtonEvidenceAt(const uint8_t ieee[8], uint8_t index, LastCommand *command);
bool getObservedEvent(const uint8_t ieee[8], uint8_t index, ObservedEvent *event);
bool getLearningCommand(const uint8_t ieee[8], LastCommand *command,
                        uint32_t after = 0, bool next = false);
#endif
bool getButtonSignatures(const uint8_t ieee[8], uint8_t endpoint,
                         uint8_t channel,
                         ButtonSignature signatures[3]);
bool configureButtons(const uint8_t ieee[8], uint8_t endpoint,
                      const ButtonConfiguration buttons[],
                      uint8_t buttonCount);

void begin();
bool isChannelAssigned(uint8_t channel);
void loop();
uint8_t deviceCount();
uint8_t networkDeviceCount();
bool getNetworkDevice(uint8_t index, NetworkDevice *info);
bool getDevice(uint8_t index, DeviceInfo *info);
Supla::LocalAction *actionSource(uint8_t channel);
bool getDiscoveredDevice(DiscoveredDevice *info);
enum class RelayMeterPreset : uint8_t { Default, Disabled, Enabled, Conflict };
struct PortableProfileView {
  const char *manufacturer;
  const char *model;
  MeasurementType type;
  uint8_t endpoint;
  RelayMeterPreset meter;
  const ButtonProfile *buttons;
  Source temperature;
  Source humidity;
  Source kpop;
  uint16_t kpopCluster;
  uint16_t kpopAttribute;
  uint8_t batteryDp;
  uint8_t binaryDp;
  uint16_t binaryFunction;
  uint8_t kpopUnit;
  uint8_t addTamper;
};
const char *portableProfileType(MeasurementType type);
bool visitPortableProfiles(uint8_t *data, size_t size,
                           void (*visit)(const PortableProfileView &, void *), void *context);
RelayMeterPreset suggestRelayMeter(const uint8_t ieee[8], uint8_t endpoint);
bool configureRelay(const uint8_t ieee[8], uint8_t endpoint, bool addMeter = false);
bool configureLighting(const uint8_t ieee[8], uint8_t endpoint);
bool configureDiscovered(MeasurementType type, Source temperature,
                         Source humidity, uint8_t batteryDp,
                         uint8_t binaryDp = 0, Source kpop = {},
                         uint16_t kpopCluster = 0,
                         uint16_t kpopAttribute = 0,
                         uint8_t kpopUnit = 0,
                         uint16_t binaryFunction = 0, bool tamper = false);
bool setBinaryFunction(const uint8_t ieee[8], uint8_t endpoint,
                       uint16_t function);
bool setKpopUnit(const uint8_t ieee[8], uint8_t endpoint, uint8_t unit);
bool addDiscovered(const uint8_t ieee[8], uint8_t endpoint,
                   MeasurementType selectedType = MeasurementType::TemperatureHumidity, bool tamper = false);
bool setLocalBindings(const uint8_t ieee[8], uint8_t endpoint, uint8_t button,
                      const LocalBinding bindings[3]);
bool isReady();
bool isPairingOpen();
uint16_t pairingSecondsRemaining();
bool pairingDeviceDetected();
bool openPairing();
bool closePairing();
bool restartRequired();
bool restartGateway();
bool removeDevice(const uint8_t ieee[8], uint8_t endpoint);
bool forgetNetworkDevice(const uint8_t ieee[8]);
}

#endif
