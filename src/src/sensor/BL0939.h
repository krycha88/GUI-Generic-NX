#pragma once
#ifdef SUPLA_BL0939

#include <Arduino.h>
#include <supla/sensor/one_phase_electricity_meter.h>

namespace Supla {
namespace Sensor {

class BL0939 : public OnePhaseElectricityMeter {
 public:
  explicit BL0939(Stream &serial);
  void onInit() override;
  void iterateAlways() override;

 private:
  void pollSerial();
  void publishSample();

  Stream &serial;
  uint32_t nextAction = 0;
  uint32_t requestedAt = 0;
  uint8_t response[35] = {};
  uint8_t received = 0;
  uint8_t step = 0;
  bool pending = false;
};

}  // namespace Sensor
}  // namespace Supla
#endif
