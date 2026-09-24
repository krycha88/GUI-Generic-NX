#include "gpio_parameter.h"

#ifdef SUPLA_GPIO_PARAMETERS

#include "../device/device_config.h"
#include "../device/storage.h"

namespace Supla {
namespace Html {

static bool isElectricalGpio(ChannelType type) {
  type = channelBase(type);
  return type == CHANNEL_RELAY || type == CHANNEL_LED ||
         type == CHANNEL_STATUS_LED || type == CHANNEL_BINARY_SENSOR ||
         type == CHANNEL_HVAC;
}

static const char *electricalTypeName(ChannelType type) {
  switch (channelBase(type)) {
    case CHANNEL_RELAY: return "Relay";
    case CHANNEL_LED: return "LED";
    case CHANNEL_STATUS_LED: return "Status LED";
    case CHANNEL_BINARY_SENSOR: return "Binary sensor";
    case CHANNEL_HVAC: return "HVAC thermostat output";
    default: return "";
  }
}

GpioParameter::GpioParameter() : Supla::CustomHtmlElement("/gpio-parameters", HTML_SECTION_BUTTON_AFTER) {
}

void GpioParameter::send(Supla::WebSender *sender) {
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    if (isElectricalGpio(config.channels[i].type)) {
      sender->tag("button").attr("type", "button")
          .attr("onclick", "location.href='/gpio-parameters'").body("GPIO Electrical Parameters");
      return;
    }
  }
}

static void sendElectricalSettings(Supla::WebSender *sender, ChannelType expectedType) {
  bool hasType = false;
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    if (channelBase(config.channels[i].type) == expectedType) {
      hasType = true;
      break;
    }
  }
  if (!hasType)
    return;

  auto box = sender->tag("div");
  box.attr("class", "box").close();
  char sectionTitle[32];
  snprintf(sectionTitle, sizeof(sectionTitle), "%s Parameters", electricalTypeName(expectedType));
  sender->tag("h3").body(sectionTitle);

  for (uint8_t i = 0; i < config.channelCount; ++i) {
    const auto &channel = config.channels[i];
    if (channelBase(channel.type) != expectedType)
      continue;

    auto settings = sender->tag("div");
    settings.attr("class", "gpio-settings").attr("style", "margin:0 -10px;padding:0 10px").close();

    char title[40];
    snprintf(title, sizeof(title), "GPIO %d", channel.gpio);
    sender->tag("h4").body(title);

    char name[20];
    snprintf(name, sizeof(name), "gpioLevel%d", channel.gpio);
    sender->labeledField(
        name, "Active state",
        [&]() {
          sender->selectInput(name, name, [&]() {
            sender->selectOption(0, "Active LOW", !channelIsInverted(channel.type));
            sender->selectOption(1, "Active HIGH", channelIsInverted(channel.type));
          });
        },
        "form-field");

    if (expectedType == CHANNEL_BINARY_SENSOR) {
      snprintf(name, sizeof(name), "gpioPullup%d", channel.gpio);
      sender->labeledField(
          name, "Internal pull-up",
          [&]() {
            sender->selectInput(name, name, [&]() {
              sender->selectOption(1, "Enabled", channelUsesPullup(channel.type));
              sender->selectOption(0, "Disabled", !channelUsesPullup(channel.type));
            });
          },
          "form-field");
    }
    settings.end();
  }
  box.end();
}

void GpioParameter::sendCustom(Supla::WebSender *sender) {
  auto form = sender->tag("form");
  form.attr("method", "POST").attr("action", "/gpio-parameters").close();
  sender->tag("style").body(".gpio-settings h4+.form-field{border-top:0}");

  sendElectricalSettings(sender, CHANNEL_RELAY);
  sendElectricalSettings(sender, CHANNEL_LED);
  sendElectricalSettings(sender, CHANNEL_STATUS_LED);
  sendElectricalSettings(sender, CHANNEL_BINARY_SENSOR);
  sendElectricalSettings(sender, CHANNEL_HVAC);

  sender->tag("button").attr("type", "submit").body("Save");
  form.end();
}

bool GpioParameter::handleResponse(const char *key, const char *value) {
  const bool isLevel = strncmp(key, "gpioLevel", 9) == 0;
  const bool isPullup = strncmp(key, "gpioPullup", 10) == 0;
  if (!isLevel && !isPullup)
    return false;

  const int gpio = atoi(key + (isLevel ? 9 : 10));
  for (uint8_t i = 0; i < config.channelCount; ++i) {
    auto &channel = config.channels[i];
    const ChannelType type = channelBase(channel.type);
    if (channel.gpio != gpio || !isElectricalGpio(channel.type) || (isPullup && type != CHANNEL_BINARY_SENSOR))
      continue;

    uint8_t flags = static_cast<uint8_t>(channel.type) & ~CHANNEL_TYPE_MASK;
    if ((isLevel && atoi(value) != 0) || (isPullup && atoi(value) == 0))
      flags |= isLevel ? CHANNEL_FLAG_INVERTED : CHANNEL_FLAG_NO_PULLUP;
    else
      flags &= ~(isLevel ? CHANNEL_FLAG_INVERTED : CHANNEL_FLAG_NO_PULLUP);
    channel.type = makeChannelType(type, flags);
    saveChannels();
    return true;
  }
  return true;
}

}  // namespace Html
}  // namespace Supla

#endif  // SUPLA_GPIO_PARAMETERS
