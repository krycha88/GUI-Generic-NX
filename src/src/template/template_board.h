#pragma once

#include "../device/device_config.h"
#include "../device/gpio_board_profiles.h"
#include "../../SuplaTemplateBoard.h"

#include <Arduino.h>
#include <supla/network/html_element.h>
#include <supla/network/web_sender.h>
#include "../network/custom_html_element.h"

// enum FunctionOld
// {
//   None = 0,
//   SI7021 = 3,
//   DS18x20 = 4,
//   I2CSCL = 5,
//   I2CSDA = 6,
//   Switch1 = 9,
//   Switch2,
//   Switch3,
//   Switch4,
//   Switch5,
//   Switch6,
//   Switch7,
//   Switch8,
//   Button1 = 17,
//   Button2,
//   Button3,
//   Button4,
//   Relay1 = 21,
//   Relay2,
//   Relay3,
//   Relay4,
//   Relay1i = 29,
//   Relay2i,
//   Relay3i,
//   Relay4i,
//   PWM1 = 37,
//   PWM2,
//   PWM3,
//   PWM4,
//   PWM5,
//   PWM1i = 46,
//   PWM2i,
//   PWM3i,
//   PWM4i,
//   PWM5i,
//   Led1 = 52,
//   Led2,
//   Led3,
//   Led4,
//   Led1i = 56,
//   Led2i,
//   Led3i,
//   Led4i,
//   Switch1n = 82,
//   Switch2n,
//   Switch3n,
//   Switch4n,
//   Switch5n,
//   Switch6n,
//   Switch7n,
//   Button1n = 90,
//   Button2n,
//   Button3n,
//   Button4n,
//   HLWBLSELi = 131,
//   HLWBLCF1,
//   HLW8012CF,
//   BL0937CF,
//   CSE7766Tx = 145,
//   CSE7766Rx,
//   ADE7953_IRQ = 156,
//   LedLink = 157,
//   LedLinki = 158,
//   Binary1 = 217,
//   Binary2,
//   Binary3,
//   Binary4,
//   Users = 255
// };

// enum FunctionNew
// {
//   NewNone = 0,
//   NewButton1 = 32,
//   NewButton2,
//   NewButton3,
//   NewButton4,
//   NewButton5,
//   NewButton6,
//   NewButton7,
//   NewButton8,
//   NewBinary1 = 50,
//   NewBinary2,
//   NewBinary3,
//   NewBinary4,
//   NewSwitch1 = 160,
//   NewSwitch2,
//   NewSwitch3,
//   NewSwitch4,
//   NewSwitch5,
//   NewSwitch6,
//   NewSwitch7,
//   NewSwitch8,
//   NewSwitch1n = 192,
//   NewSwitch2n,
//   NewSwitch3n,
//   NewSwitch4n,
//   NewSwitch5n,
//   NewSwitch6n,
//   NewSwitch7n,
//   NewRelay1 = 224,
//   NewRelay2,
//   NewRelay3,
//   NewRelay4,
//   NewRelay5,
//   NewRelay6,
//   NewRelay7,
//   NewRelay8,
//   NewRelay1i = 256,
//   NewRelay2i,
//   NewRelay3i,
//   NewRelay4i,
//   NewRelay5i,
//   NewRelay6i,
//   NewRelay7i,
//   NewRelay8i,
//   NewButton1n = 64,
//   NewButton2n,
//   NewButton3n,
//   NewButton4n,
//   NewLed1 = 288,
//   NewLed2,
//   NewLed3,
//   NewLed4,
//   NewLed1i = 320,
//   NewLed2i,
//   NewLed3i,
//   NewLed4i,
//   NewPWM1 = 416,
//   NewPWM2,
//   NewPWM3,
//   NewPWM4,
//   NewPWM5,
//   NewPWM1i = 448,
//   NewPWM2i,
//   NewPWM3i,
//   NewPWM4i,
//   NewPWM5i,
//   NewLedLink = 544,
//   NewLedLinki = 576,
//   NewI2CSCL = 608,
//   NewI2CSCL2 = 609,
//   NewI2CSDA = 640,
//   NewI2CSDA2 = 641,
//   NewSI7021 = 1248,
//   NewDS18x20 = 1312,
//   NewHLWBLSELi = 2624,
//   NewHLWBLCF1 = 2656,
//   NewHLW8012CF = 2688,
//   NewBL0937CF = 2720,
//   NewCSE7766Tx = 3072,
//   NewCSE7766Rx = 3104,
//   NewADE7953_IRQ = 3456,
//   NewTemperatureAnalog = 4736,
//   NewEthPOWER = 5536,
//   NewEthMDC = 5568,
//   NewEthMDIO = 5600,
//   NewUsers = 1
// };

namespace Supla {
namespace Html {
class TemplateParameter : public Supla::CustomHtmlElement {
 public:
  TemplateParameter();
  int getOrCreateTemplateGroup(int base, int gpioJSON);
  int getFunctionIndexFromEnum(int id);
  uint8_t getGPIO(uint8_t gpio);
  GpioFunction mapTemplateToFunction(int id);
  int mapFunctionToTemplate(const ChannelConfig &channel);
  void configureDefaultLadder(int gpio);
  void sendTemplateJson(Supla::WebSender *sender);
  void applyTemplateToChannels(const char *board);
  int convertOldToNew(int oldId);
  void send(Supla::WebSender *sender) override;
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
};

}  // namespace Html
}  // namespace Supla
