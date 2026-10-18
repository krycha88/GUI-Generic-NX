// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <new>
#include "src/src/html/settings_fields.h"

using Supla::Html::SettingsFields;
enum { HTML_SECTION_FORM, HTML_SECTION_NETWORK, HTML_SECTION_PROTOCOL };
enum { STATUS_CONFIG_MODE = 1 };
enum class SettingsPageKind { Wifi, Ethernet, Gpio, Supla, Mqtt, Hvac, Additional, General };
struct DeviceStub { int getCurrentStatus() const { return 0; } } SuplaDevice;

namespace Supla {
namespace Storage {
inline void* ConfigInstance() { static int config; return &config; }
}
class HtmlElement {
 public:
  int section = HTML_SECTION_FORM;
  HtmlElement* following = nullptr;
  std::string html;
  std::map<std::string, std::string> stored;
  int calls = 0;
  int completions = 0;
  static HtmlElement* head;
  static HtmlElement* begin() { return head; }
  HtmlElement* next() { return following; }
  void send(WebSender* sender) { sender->send(html.c_str()); }
  bool handleResponse(const char* key, const char* value) {
    ++calls;
    stored[key] = value;
    return true;
  }
  void onProcessingEnd() { ++completions; }
};
HtmlElement* HtmlElement::head = nullptr;
namespace Html {
class SettingsHvacParameters : public HtmlElement {
 public:
  int channel = 0;
  int saves = 0;
  bool saveResult = true;
  SettingsHvacParameters* nextSettings = nullptr;
  static SettingsHvacParameters* first;
  int channelNumber() const { return channel; }
  bool save() { ++saves; return saveResult; }
};
SettingsHvacParameters* SettingsHvacParameters::first = nullptr;
}
}

using Supla::Html::SettingsHvacParameters;

Supla::HtmlElement* wifi = nullptr;
Supla::HtmlElement* protocol = nullptr;
Supla::HtmlElement* deviceName = nullptr;
Supla::HtmlElement* gpio = nullptr;
Supla::HtmlElement* ethernet = nullptr;
void sendSuplaSettings(Supla::WebSender* sender, bool) {
  sender->send("<input name='protocol_supla'><input name='svr'>");
}
void sendMqttSettings(Supla::WebSender* sender, bool) {
  sender->send("<input name='protocol_mqtt'><input name='mqttserver'>");
}

// Execute the current production routing and save functions, not copies.
#include "settings_save.inc"

int checks = 0;
void check(bool condition, const char* message) {
  ++checks;
  if (!condition) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}

void parserTests() {
  ESPWebServer request;
  request.parameters = {{"plain", "x"}, {"choice", "y"}, {"notes", "z"}};
  uint8_t bits[1] = {};
  SettingsFields fields(nullptr, &request, bits);
  const std::string html =
      "<INPUT name=plain><select name='choice'></select><textarea name=\"notes\"></textarea>"
      "<input type=checkbox name='unchecked'><input type=radio name='radio'>"
      "<input disabled name='disabled'><button name='button'>OK</button>"
      "<input type=submit name='submit'>"
      "<script>var text=\"<input name='fake'>\";</script>"
      "<style>/* <input name='fake2'> */</style>";
  for (const char character : html) fields.send(&character, 1);
  check(fields.valid, "fragmented HTML, optional checkbox/radio, disabled and raw text");
  check(fields.controls == 5, "only successful controls counted");
  check(bits[0] == 7, "request field bitset");

  SettingsFields missing(nullptr, &request);
  missing.send("<input name='required'>");
  check(!missing.valid, "missing required field rejected");
  SettingsFields overflow;
  const std::string longName = "<input name='" + std::string(64, 'a') + "'>";
  overflow.send(longName.c_str());
  check(!overflow.valid, "overlong name rejected");
  SettingsFields boundary;
  const std::string maxName = "<input name='" + std::string(63, 'a') + "'>";
  boundary.send(maxName.c_str());
  check(boundary.valid, "maximum name accepted");
}

void saveTests() {
  Supla::HtmlElement protocols, additional;
  protocols.section = HTML_SECTION_PROTOCOL;
  protocols.following = &additional;
  additional.html = "<select name='led'></select><input type=checkbox name='local'>";
  Supla::HtmlElement::head = &protocols;
  protocol = &protocols;

  ESPWebServer request;
  request.parameters = {{"csrf", "token"}, {"rbt", "0"}, {"_settings_0", "1"},
                        {"protocol_supla", "1"}, {"svr", "server"}};
  check(saveForm(SettingsPageKind::Supla, &request), "SUPLA save accepted");
  check(protocols.stored.count("protocol_supla") == 1 &&
        protocols.stored.count("protocol_mqtt") == 0, "SUPLA isolated from MQTT");
  check(additional.calls == 0 && additional.completions == 0, "SUPLA leaves Additional untouched");
  request.parameters = {{"csrf", "token"}, {"rbt", "0"}, {"_settings_0", "1"},
                        {"protocol_mqtt", "1"}, {"mqttserver", "broker"}};
  check(saveForm(SettingsPageKind::Mqtt, &request), "MQTT save accepted");
  check(protocols.stored.at("svr") == "server", "MQTT preserves SUPLA value");
  const auto savedProtocols = protocols.stored;
  request.parameters = {{"csrf", "token"}, {"rbt", "0"}, {"_settings_1", "1"}, {"led", "2"}};
  check(saveForm(SettingsPageKind::Additional, &request), "unchecked checkbox save accepted");
  check(protocols.stored == savedProtocols && additional.completions == 1,
        "Additional isolated from protocols, completion handles absent checkbox");

  const auto valid = request.parameters;
  const int calls = protocols.calls + additional.calls;
  const int completions = protocols.completions + additional.completions;
  const auto reject = [&](const char* label) {
    check(!saveForm(SettingsPageKind::Additional, &request), label);
    check(protocols.calls + additional.calls == calls &&
          protocols.completions + additional.completions == completions,
          "rejected request has no handler side effects");
  };
  request.parameters.push_back({"protocol_mqtt", "0"});
  reject("foreign page field rejected");
  request.parameters = valid;
  request.parameters.push_back({"led", "1"});
  reject("duplicate field rejected");
  request.parameters = valid;
  request.parameters.erase(request.parameters.begin() + 2);
  reject("missing marker rejected");
  request.parameters = valid;
  request.parameters.pop_back();
  reject("missing required field rejected");
  request.parameters = valid;
  request.parameters[2].second = "0";
  reject("invalid marker rejected");
  request.parameters = valid;
  std::swap(request.parameters[0], request.parameters[1]);
  reject("CSRF must be first");
  Supla::HtmlElement::head = nullptr;
  protocol = nullptr;
}

void hvacEthernetTests() {
  Supla::HtmlElement network, additional;
  SettingsHvacParameters first, second;
  network.section = HTML_SECTION_NETWORK;
  network.html = "<input type=checkbox name='eth_en'><input name='eth_ip'>";
  additional.html = "<input name='led'>";
  first.channel = 4;
  first.html = "<input name='hv4_r_lo'>";
  second.channel = 7;
  second.html = "<input name='hv7_r_lo'>";
  network.following = &additional;
  additional.following = &first;
  first.following = &second;
  first.nextSettings = &second;
  SettingsHvacParameters::first = &first;
  Supla::HtmlElement::head = &network;
  ethernet = &network;
  ESPWebServer request;

  check(selectedHvac(&request, false) == &first, "GET selects first thermostat by default");
  check(selectedHvac(&request, true) == nullptr, "POST requires channel");
  check(!includes(SettingsPageKind::Additional, &first, nullptr) &&
        !includes(SettingsPageKind::Additional, &second, nullptr), "HVAC excluded from Additional");
  check(!includes(SettingsPageKind::General, &network, nullptr), "Ethernet excluded from General");

  request.parameters = {{"csrf", "token"}, {"rbt", "0"}, {"_settings_0", "1"},
                        {"eth_ip", "192.168.1.9"}};
  check(saveForm(SettingsPageKind::Ethernet, &request), "Ethernet with unchecked enable accepted");
  check(network.completions == 1 && additional.calls == 0 && first.calls == 0 &&
        second.calls == 0, "Ethernet only invokes its handler and completion");
  request.parameters.push_back({"led", "1"});
  check(!saveForm(SettingsPageKind::Ethernet, &request) && network.calls == 1 &&
        network.completions == 1, "Ethernet rejects foreign field before writes");

  request.parameters = {{"csrf", "token"}, {"rbt", "0"}, {"_settings_1", "1"}, {"led", "2"}};
  check(saveForm(SettingsPageKind::Additional, &request), "Additional save with thermostats accepted");
  check(first.calls == 0 && second.calls == 0 && network.calls == 1,
        "Additional leaves HVAC and Ethernet untouched");

  request.parameters = {{"csrf", "token"}, {"rbt", "0"}, {"channel", "7"},
                        {"_settings_3", "1"}, {"hv7_r_lo", "10"}};
  check(saveForm(SettingsPageKind::Hvac, &request), "selected thermostat save accepted");
  check(second.calls == 1 && second.saves == 1 && second.completions == 0 &&
        first.calls == 0 && first.saves == 0 && additional.calls == 1 && network.calls == 1,
        "HVAC invokes selected save only, preserving other components");
  const auto valid = request.parameters;
  const auto reject = [&](const char* label) {
    check(!saveForm(SettingsPageKind::Hvac, &request), label);
    check(first.calls == 0 && first.saves == 0 && second.calls == 1 && second.saves == 1,
          "invalid HVAC request has no handler side effects");
  };
  request.parameters.push_back({"hv4_r_lo", "20"});
  reject("other thermostat field rejected");
  request.parameters = valid;
  request.parameters[3].first = "_settings_2";
  reject("other thermostat marker rejected");
  for (const char* channel : {"", "-1", "7x", "1000", "99"}) {
    request.parameters = valid;
    request.parameters[2].second = channel;
    reject("malformed or unknown channel rejected");
  }
  request.parameters = valid;
  request.parameters.erase(request.parameters.begin() + 2);
  reject("missing POST channel rejected");
  request.parameters = valid;
  second.saveResult = false;
  check(!saveForm(SettingsPageKind::Hvac, &request) && second.saves == 2,
        "HVAC save failure propagated to caller");
  Supla::HtmlElement::head = nullptr;
  SettingsHvacParameters::first = nullptr;
  ethernet = nullptr;
}

int main() {
  parserTests();
  saveTests();
  hvacEthernetTests();
  std::printf("PASS: %d parser and save assertions\n", checks);
}
