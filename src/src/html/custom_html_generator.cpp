#include "../network/flash_web.h"
#include "custom_html_generator.h"
#include "web_message.h"
#include "settings_pages.h"
#ifdef SUPLA_CHANNEL_READINGS
#include <supla/channels/channel.h>
#include <math.h>
#if defined(SUPLA_PZEM) || defined(SUPLA_HLW8012) || defined(SUPLA_CSE7766) || \
    defined(SUPLA_CSE7761) || defined(SUPLA_BL0939) || defined(SUPLA_INA219)
#define SUPLA_CHANNEL_READINGS_METER
#endif
#endif

namespace Supla {

void CustomHtmlGenerator::sendForm(Supla::WebSender *sender) {
#ifdef SUPLA_CHANNEL_READINGS
  Supla::sendFlash(sender, PSTR("<style>"
      "#cr{margin:12px 0 20px;border-radius:10px;overflow:hidden}"
      "#cr table{width:100%;border-collapse:collapse;text-align:left;background:#f4f6f8;color:#17212b}"
      "#cr th,#cr td{padding:12px;vertical-align:top;"
      "text-align:left;border-bottom:1px solid #d6dde3;line-height:1.6;overflow-wrap:anywhere}"
      "#cr th{width:28%;font-weight:600}"
      "#cr tr:nth-child(even){background:#e8edf1}"
      "#cr tr:last-child>*{border-bottom:0}"
      "</style><div id='cr' aria-live='polite'>"));
  sendChannelReadings(sender);
  Supla::sendFlash(sender, PSTR("</div><script>"
      "(()=>{async function u(){try{if(!document.hidden){"
      "let r=await fetch('/?channel_readings=1',{cache:'no-store'});"
      "if(r.ok){let t=await r.text();if(t.startsWith('<table'))"
      "document.getElementById('cr').innerHTML=t}}"
      "}catch(e){}setTimeout(u,2000)}setTimeout(u,2000)})();"
      "</script>"));
#endif
  Html::SettingsPage::sendGeneral(sender);
  for (auto element = HtmlElement::begin(); element; element = element->next()) {
    if (element->section == HTML_SECTION_BUTTON_BEFORE || element->section == HTML_SECTION_BUTTON_AFTER)
      element->send(sender);
  }
  auto form = sender->tag("form");
  form.attr("method", "post").attr("action", "/").close();
  sender->sendCsrfField();
  Supla::sendFlash(sender, PSTR("<button type=\"submit\" name=\"rbt\" value=\"1\">RESTART</button>"));
  form.end();
}

#ifdef SUPLA_CHANNEL_READINGS
namespace {
const char readingBegin[] PROGMEM = "<div>";
const char readingEnd[] PROGMEM = "</div>";
const char readingPercent[] PROGMEM = "%";
const char readingDegrees[] PROGMEM = "\xC2\xB0" "C";

void sendReadingText(Supla::WebSender *sender, const char *text) {
  sender->sendStatic(readingBegin, sizeof(readingBegin) - 1);
  sender->sendStatic(text, static_cast<size_t>(-1), true);
  sender->sendStatic(readingEnd, sizeof(readingEnd) - 1);
}

void sendReadingValue(Supla::WebSender *sender, const char *name, const char *value, const char *unit) {
  sender->sendStatic(readingBegin, sizeof(readingBegin) - 1);
  sender->sendStatic(name, static_cast<size_t>(-1), true);
  sender->sendStatic(PSTR(": "));
  if (!value) sender->sendStatic(PSTR("unavailable"));
  else {
    sender->sendSafe(value);
    sender->sendStatic(PSTR(" "));
    sender->sendStatic(unit, static_cast<size_t>(-1), true);
  }
  sender->sendStatic(readingEnd, sizeof(readingEnd) - 1);
}

void sendReading(Supla::WebSender *sender, const char *name, double value, const char *unit) {
  char text[96];
  if (isfinite(value)) {
    int size = SUPLA_WEB_SNPRINTF(text, sizeof(text), "%.3f", value);
    if (size > 0 && size < static_cast<int>(sizeof(text))) {
      for (int i = 0; i < 3 && text[size - 1] == '0'; ++i) text[--size] = '\0';
      if (text[size - 1] == '.') text[--size] = '\0';
    }
    sendReadingValue(sender, name, text, unit);
  } else sendReadingValue(sender, name, nullptr, unit);
}

void sendIntegerReading(Supla::WebSender *sender, const char *name, int value, const char *unit) {
  char text[12];
  SUPLA_WEB_SNPRINTF(text, sizeof(text), "%d", value);
  sendReadingValue(sender, name, text, unit);
}

#ifdef SUPLA_CHANNEL_READINGS_METER
void sendMeterReadings(Supla::WebSender *sender, Supla::Channel *channel) {
  TElectricityMeter_ExtendedValue_V3 meter = {};
  if (!channel->getExtValueAsElectricityMeter(&meter)) {
    sendReadingText(sender, PSTR("Readings unavailable"));
    return;
  }
  const auto flags = meter.measured_values;
  if (meter.m_count > 0 && (flags & EM_VAR_FREQ))
    sendReading(sender, PSTR("Frequency"), meter.m[0].freq / 100.0, PSTR("Hz"));
  for (int phase = 0; phase < 3; ++phase) {
    char name[24];
    SUPLA_WEB_SNPRINTF(name, sizeof(name), "Phase L%d", phase + 1);
    sender->sendStatic(PSTR("<strong>"));
    sender->sendSafe(name);
    sender->sendStatic(PSTR("</strong>"));
    if (meter.m_count > 0) {
      const auto &m = meter.m[0];
      if (flags & EM_VAR_VOLTAGE) sendReading(sender, PSTR("Voltage"), m.voltage[phase] / 100.0, PSTR("V"));
      if (flags & EM_VAR_CURRENT) sendReading(sender, PSTR("Current"), m.current[phase] / ((flags & EM_VAR_CURRENT_OVER_65A) ? 100.0 : 1000.0), PSTR("A"));
      if (flags & EM_VAR_POWER_ACTIVE) sendReading(sender, PSTR("Active power"), m.power_active[phase] / 100000.0, (flags & EM_VAR_POWER_ACTIVE_KW) ? PSTR("kW") : PSTR("W"));
      if (flags & EM_VAR_POWER_REACTIVE) sendReading(sender, PSTR("Reactive power"), m.power_reactive[phase] / 100000.0, (flags & EM_VAR_POWER_REACTIVE_KVAR) ? PSTR("kvar") : PSTR("var"));
      if (flags & EM_VAR_POWER_APPARENT) sendReading(sender, PSTR("Apparent power"), m.power_apparent[phase] / 100000.0, (flags & EM_VAR_POWER_APPARENT_KVA) ? PSTR("kVA") : PSTR("VA"));
      if (flags & EM_VAR_POWER_FACTOR) sendReading(sender, PSTR("Power factor"), m.power_factor[phase] / 1000.0, PSTR(""));
      if (flags & EM_VAR_PHASE_ANGLE) sendReading(sender, PSTR("Phase angle"), m.phase_angle[phase] / 10.0, PSTR("deg"));
    }
    if (flags & EM_VAR_FORWARD_ACTIVE_ENERGY) sendReading(sender, PSTR("Imported energy"), meter.total_forward_active_energy[phase] / 100000.0, PSTR("kWh"));
    if (flags & EM_VAR_REVERSE_ACTIVE_ENERGY) sendReading(sender, PSTR("Exported energy"), meter.total_reverse_active_energy[phase] / 100000.0, PSTR("kWh"));
    if (flags & EM_VAR_FORWARD_REACTIVE_ENERGY) sendReading(sender, PSTR("Imported reactive energy"), meter.total_forward_reactive_energy[phase] / 100000.0, PSTR("kvarh"));
    if (flags & EM_VAR_REVERSE_REACTIVE_ENERGY) sendReading(sender, PSTR("Exported reactive energy"), meter.total_reverse_reactive_energy[phase] / 100000.0, PSTR("kvarh"));
  }
  if (flags & EM_VAR_FORWARD_ACTIVE_ENERGY_BALANCED) sendReading(sender, PSTR("Balanced imported energy"), meter.total_forward_active_energy_balanced / 100000.0, PSTR("kWh"));
  if (flags & EM_VAR_REVERSE_ACTIVE_ENERGY_BALANCED) sendReading(sender, PSTR("Balanced exported energy"), meter.total_reverse_active_energy_balanced / 100000.0, PSTR("kWh"));
  if (flags & EM_VAR_VOLTAGE_PHASE_ANGLE_12) sendReading(sender, PSTR("Voltage angle L1-L2"), meter.voltage_phase_angle_12 / 10.0, PSTR("deg"));
  if (flags & EM_VAR_VOLTAGE_PHASE_ANGLE_13) sendReading(sender, PSTR("Voltage angle L1-L3"), meter.voltage_phase_angle_13 / 10.0, PSTR("deg"));
  if (flags & EM_VAR_VOLTAGE_PHASE_SEQUENCE) sendReadingText(sender, (meter.phase_sequence & EM_PHASE_SEQUENCE_VOLTAGE) ? PSTR("Voltage sequence: 132") : PSTR("Voltage sequence: 123"));
  if (flags & EM_VAR_CURRENT_PHASE_SEQUENCE) sendReadingText(sender, (meter.phase_sequence & EM_PHASE_SEQUENCE_CURRENT) ? PSTR("Current sequence: 132") : PSTR("Current sequence: 123"));
}
#endif
}

void CustomHtmlGenerator::sendChannelReadings(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<table><tbody>"));
  for (auto channel = Channel::Begin(); channel; channel = channel->next()) {
    char label[40];
    sender->sendStatic(PSTR("<tr><th scope='row'><div>Channel #"));
    sender->send(channel->getChannelNumber());
    sender->sendStatic(readingEnd, sizeof(readingEnd) - 1);
    if (channel->getInitialCaption()) {
      sender->sendStatic(readingBegin, sizeof(readingBegin) - 1);
      sender->sendSafe(channel->getInitialCaption());
      sender->sendStatic(readingEnd, sizeof(readingEnd) - 1);
    }
    sender->sendStatic(PSTR("</th><td>"));
    [&]() {
      if (!channel->isStateOnline() || channel->isStateOnlineAndNotAvailable()) {
        sendReadingText(sender, PSTR("Unavailable"));
        return;
      }
#ifdef SUPLA_ROLLERSHUTTER
      const auto function = channel->getDefaultFunction();
      if (function == SUPLA_CHANNELFNC_CONTROLLINGTHEROLLERSHUTTER ||
          function == SUPLA_CHANNELFNC_CONTROLLINGTHEFACADEBLIND ||
          function == SUPLA_CHANNELFNC_ROLLER_GARAGE_DOOR) {
        if (channel->getValueIsCalibrating()) sendReadingText(sender, PSTR("Calibrating"));
        else sendIntegerReading(sender, PSTR("Closed"), channel->getValueClosingPercentage(), readingPercent);
        if (function == SUPLA_CHANNELFNC_CONTROLLINGTHEFACADEBLIND)
          sendIntegerReading(sender, PSTR("Tilt"), channel->getValueTilt(), readingPercent);
        return;
      }
#endif
      switch (channel->getChannelType()) {
#if defined(SUPLA_DS18B20) || defined(SUPLA_DHT22) || defined(SUPLA_BMP180) || \
    defined(SUPLA_BMP280) || defined(SUPLA_BME280)
        case SUPLA_CHANNELTYPE_THERMOMETER:
          sendReading(sender, PSTR("Temperature"), channel->getValueDouble() <= -273 ? NAN : channel->getValueDouble(), readingDegrees); break;
#endif
#if defined(SUPLA_DHT22) || defined(SUPLA_BME280)
        case SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR:
          sendReading(sender, PSTR("Temperature"), channel->getValueDoubleFirst() <= -273 ? NAN : channel->getValueDoubleFirst(), readingDegrees);
          sendReading(sender, PSTR("Humidity"), channel->getValueDoubleSecond() < 0 ? NAN : channel->getValueDoubleSecond(), readingPercent); break;
        case SUPLA_CHANNELTYPE_HUMIDITYSENSOR: sendReading(sender, PSTR("Humidity"), channel->getValueDouble() == -1 ? NAN : channel->getValueDouble(), readingPercent); break;
#endif
        case SUPLA_CHANNELTYPE_DISTANCESENSOR: sendReading(sender, PSTR("Distance"), channel->getValueDouble() == -1 ? NAN : channel->getValueDouble(), PSTR("m")); break;
        case SUPLA_CHANNELTYPE_WINDSENSOR: sendReading(sender, PSTR("Wind"), channel->getValueDouble() == -1 ? NAN : channel->getValueDouble(), PSTR("m/s")); break;
#if defined(SUPLA_BMP180) || defined(SUPLA_BMP280) || defined(SUPLA_BME280)
        case SUPLA_CHANNELTYPE_PRESSURESENSOR: sendReading(sender, PSTR("Pressure"), channel->getValueDouble() == -1 ? NAN : channel->getValueDouble(), PSTR("hPa")); break;
#endif
        case SUPLA_CHANNELTYPE_RAINSENSOR: sendReading(sender, PSTR("Rain"), channel->getValueDouble() == -1 ? NAN : channel->getValueDouble(), PSTR("l/m2")); break;
        case SUPLA_CHANNELTYPE_WEIGHTSENSOR: sendReading(sender, PSTR("Weight"), channel->getValueDouble() == -1 ? NAN : channel->getValueDouble(), PSTR("kg")); break;
        case SUPLA_CHANNELTYPE_GENERAL_PURPOSE_MEASUREMENT:
        case SUPLA_CHANNELTYPE_GENERAL_PURPOSE_METER: sendReading(sender, PSTR("Value"), channel->getValueDouble(), PSTR("")); break;
        case SUPLA_CHANNELTYPE_BINARYSENSOR: sendReadingText(sender, channel->getValueBool() ? PSTR("Sensor: active") : PSTR("Sensor: inactive")); break;
#if defined(SUPLA_RELAY) || defined(SUPLA_ROLLERSHUTTER)
        case SUPLA_CHANNELTYPE_RELAY: sendReadingText(sender, channel->getValueBool() ? PSTR("Relay: ON") : PSTR("Relay: OFF")); break;
#endif
#ifdef SUPLA_RGBW
        case SUPLA_CHANNELTYPE_DIMMER:
        case SUPLA_CHANNELTYPE_RGBLEDCONTROLLER:
        case SUPLA_CHANNELTYPE_DIMMERANDRGBLED:
          if (channel->getChannelType() != SUPLA_CHANNELTYPE_RGBLEDCONTROLLER)
            sendIntegerReading(sender, PSTR("Brightness"), channel->getValueBrightness(), readingPercent);
          if (channel->getChannelType() != SUPLA_CHANNELTYPE_DIMMER) {
            SUPLA_WEB_SNPRINTF(label, sizeof(label), "RGB: %u, %u, %u", channel->getValueRed(), channel->getValueGreen(), channel->getValueBlue());
            sender->sendStatic(readingBegin, sizeof(readingBegin) - 1);
            sender->sendSafe(label);
            sender->sendStatic(readingEnd, sizeof(readingEnd) - 1);
            sendIntegerReading(sender, PSTR("Color brightness"), channel->getValueColorBrightness(), readingPercent);
          }
          sendIntegerReading(sender, PSTR("White temperature (raw)"), channel->getValueWhiteTemperature(), PSTR("")); break;
#endif
        case SUPLA_CHANNELTYPE_IMPULSE_COUNTER:
          SUPLA_WEB_SNPRINTF(label, sizeof(label), "Impulses: %llu", static_cast<unsigned long long>(channel->getValueInt64()));
          sender->sendStatic(readingBegin, sizeof(readingBegin) - 1);
          sender->sendSafe(label);
          sender->sendStatic(readingEnd, sizeof(readingEnd) - 1); break;
#ifdef SUPLA_CHANNEL_READINGS_METER
        case SUPLA_CHANNELTYPE_ELECTRICITY_METER: sendMeterReadings(sender, channel); break;
#endif
#ifdef SUPLA_HVAC
        case SUPLA_CHANNELTYPE_HVAC:
          sender->sendStatic(readingBegin, sizeof(readingBegin) - 1);
          sender->sendSafe(channel->getHvacModeCstr());
          sender->sendStatic(readingEnd, sizeof(readingEnd) - 1);
          if (channel->getHvacIsOnRaw() > 2) sendIntegerReading(sender, PSTR("Output"), channel->getHvacIsOnPercent(), readingPercent);
          else sendReadingText(sender, channel->getHvacIsOnBool() ? PSTR("Output: ON") : PSTR("Output: OFF"));
          if (channel->isHvacFlagSetpointTemperatureHeatSet()) sendReading(sender, PSTR("Heating setpoint"), channel->getHvacSetpointTemperatureHeat() / 100.0, readingDegrees);
          if (channel->isHvacFlagSetpointTemperatureCoolSet()) sendReading(sender, PSTR("Cooling setpoint"), channel->getHvacSetpointTemperatureCool() / 100.0, readingDegrees);
          if (channel->isHvacFlagThermometerError()) sendReadingText(sender, PSTR("Thermometer error"));
          break;
#endif
        case SUPLA_CHANNELTYPE_VALVE_OPENCLOSE:
        case SUPLA_CHANNELTYPE_VALVE_PERCENTAGE: sendIntegerReading(sender, PSTR("Valve open"), channel->getValveOpenState(), readingPercent); break;
        case SUPLA_CHANNELTYPE_CONTAINER:
          if (channel->getContainerFillValue() < 0) sendReading(sender, PSTR("Fill"), NAN, readingPercent);
          else sendIntegerReading(sender, PSTR("Fill"), channel->getContainerFillValue(), readingPercent);
          break;
        case SUPLA_CHANNELTYPE_ACTIONTRIGGER: sendReadingText(sender, PSTR("Action trigger (no continuous reading)")); break;
        default: sendReadingText(sender, PSTR("Unsupported channel type")); break;
      }
    }();
    sender->sendStatic(PSTR("</td></tr>"));
  }
  Supla::sendFlash(sender, PSTR("</tbody></table>"));
}
#endif


const char wrapperBegin[] PROGMEM =
    "<div class=\"wrapper\">"
    "<div class=\"content\">";

void CustomHtmlGenerator::sendPageBegin(Supla::WebSender *sender) {
  sendHeaderBegin(sender);
  sendHeader(sender);
  sendHeaderEnd(sender);
  sendBodyBegin(sender);

  Supla::sendFlash(sender, wrapperBegin);
  sendLogo(sender);
  Supla::sendFlash(sender, PSTR("<div id='loader'>Loading...</div>"));

  Supla::sendFlash(sender, PSTR("<div class='form' id='form_content'>"));
  sendDeviceInfo(sender);

  WebMessage::send(sender);
}

void CustomHtmlGenerator::sendPageEnd(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<button type=\"button\" onclick=\"location.href='/';\">"
      "HOME"
      "</button>"));
  Supla::sendFlash(sender, PSTR("</div></div></div>"));
  sendBodyEnd(sender);
}

}  // namespace Supla
