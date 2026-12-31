// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "direct_links.h"
#include "../language/language.h"
#ifdef SUPLA_DIRECT_LINKS
#include "direct_links_parser.h"
#if defined(ARDUINO_ARCH_ESP8266) && defined(SUPLA_OLED)
#include "../display/oled.h"
#endif
#include "../network/custom_html_element.h"
#include "../network/flash_web.h"
#include "../html/web_message.h"
#include "../device/device_config.h"
#include <supla/channel_element.h>
#include <supla/log_wrapper.h>
#include <supla/network/network.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <supla/sensor/electricity_meter.h>
#include <supla/sensor/general_purpose_measurement.h>
#include <time.h>
#ifdef ARDUINO_ARCH_ESP8266
#include <ESP8266WiFi.h>
#include <WiFiClientSecureBearSSL.h>
#else
#include <WiFi.h>
#include "../network/secure_client.h"
#ifndef SUPLA_ESP_SSLCLIENT
#include <mbedtls/ssl.h>
#endif
#ifndef CONFIG_IDF_TARGET_ESP32S2
#define SUPLA_DIRECT_LINKS_VERIFY_CA
#include "direct_links_ca.h"
#endif
#endif

namespace DirectLinks {

#ifdef ARDUINO_ARCH_ESP8266
constexpr uint8_t SlotCount = 1;
#else
constexpr uint8_t SlotCount = 6;
#endif
constexpr size_t UrlSize = 256;
constexpr uint8_t FirstChannel = 122;
#ifdef CONFIG_IDF_TARGET_ESP32S2
constexpr uint32_t TlsRetryDelayMs = 1000;
#endif
static_assert(FirstChannel + SlotCount <= SUPLA_CHANNELMAXCOUNT, "Direct Links channel numbers exceed SUPLA limit");

struct Settings {
  char url[UrlSize] = {};
  uint16_t interval = 60;
  uint8_t type = Temperature;
  uint8_t enabled = 0;
};

struct Address {
  char host[64] = {};
  char path[UrlSize] = {};
  uint16_t port = 0;
  bool tls = false;
};

static bool parseAddress(const char *url, Address &out) {
  const char *host = nullptr;
  if (!strncmp(url, "https://", 8)) { host = url + 8; out.tls = true; out.port = 443; }
  else if (!strncmp(url, "http://", 7)) { host = url + 7; out.tls = false; out.port = 80; }
  else return false;
  const char *path = strchr(host, '/');
  if (!path || strncmp(path, "/direct/", 8)) return false;
  const char *colon = nullptr;
  for (const char *p = host; p < path; p++) {
    if (*p == ':') { if (colon) return false; colon = p; }
    else if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
               (*p >= '0' && *p <= '9') || *p == '.' || *p == '-')) return false;
  }
  size_t len = (colon ? colon : path) - host;
  if (!len || len >= sizeof(out.host)) return false;
  memcpy(out.host, host, len);
  out.host[len] = 0;
  if (colon) {
    uint32_t port = 0;
    if (colon + 1 == path) return false;
    for (const char *p = colon + 1; p < path; p++) {
      if (*p < '0' || *p > '9') return false;
      port = port * 10 + (*p - '0');
      if (port > 65535) return false;
    }
    if (!port) return false;
    out.port = port;
  }
  for (const char *p = path; *p; p++)
    if (static_cast<unsigned char>(*p) <= 32 || static_cast<unsigned char>(*p) >= 127 || *p == '#') return false;
  const char *readPath = strstr(path, "/read?format=json");
  size_t pathLength = readPath ? static_cast<size_t>(readPath - path) : strlen(path);
  if (!readPath && pathLength >= 5 && !strcmp(path + pathLength - 5, "/read")) pathLength -= 5;
  if ((readPath && readPath[17]) || (!readPath && strchr(path, '?')) || pathLength == 8 ||
      pathLength + 17 >= sizeof(out.path)) return false;
  memcpy(out.path, path, pathLength);
  memcpy(out.path + pathLength, "/read?format=json", 18);
  return true;
}

static void storageKey(uint8_t slot, char *key, size_t size) {
  snprintf(key, size, "dl%u_v1", slot);
}

static void load(uint8_t slot, Settings &s) {
  s = Settings{};
  auto cfg = Supla::Storage::ConfigInstance();
  char key[12];
  storageKey(slot, key, sizeof(key));
  if (!cfg || !cfg->getBlob(key, reinterpret_cast<char *>(&s), sizeof(s))) s = Settings{};
  if (s.url[UrlSize - 1] || s.type < Temperature || s.type > ImpulseCounter || s.interval < 15 ||
      s.interval > 3600 || s.enabled > 1) s = Settings{};
}

class RemoteMeasurement : public Supla::Sensor::GeneralPurposeMeasurement {
 public:
  RemoteMeasurement() : GeneralPurposeMeasurement(nullptr, false) {}
  void iterateAlways() override {}
};

class RemoteMeter : public Supla::Sensor::ElectricityMeter {
 public:
  explicit RemoteMeter(bool single) {
    getChannel()->unsetFlag(SUPLA_CHANNEL_FLAG_CALCFG_RESET_COUNTERS);
    if (single) {
      getChannel()->setFlag(SUPLA_CHANNEL_FLAG_PHASE2_UNSUPPORTED);
      getChannel()->setFlag(SUPLA_CHANNEL_FLAG_PHASE3_UNSUPPORTED);
    }
  }
  void onInit() override {}
  void iterateAlways() override {}
  void readValuesFromDevice() override {}
  void beginMeasurement() {
    resetReadParameters();
    emValue.measured_values = 0;
  }
};

struct Runtime {
  Supla::Channel *channel = nullptr;
  RemoteMeter *meter = nullptr;
  uint32_t lastAttempt = 0, lastSuccess = 0;
  uint16_t interval = 60;
  Type type = Disabled;
  const char *status = S_DISABLED;
  bool succeeded = false;
#ifdef ARDUINO_ARCH_ESP32
  int tlsError = 0;
#endif
};

static Runtime slots[SlotCount];
static bool restartRequired = false;

class Manager : public Supla::Element {
 public:
  void iterateAlways() override;
  void stop() {
#if defined(ARDUINO_ARCH_ESP8266) && defined(SUPLA_OLED) && defined(SUPLA_DIRECT_LINKS)
   // SuplaOled::setTlsPaused(false);
#endif
    if (client) client->stop();
    client = nullptr;
    delete secure;
    secure = nullptr;
    state = Idle;
  }

 private:
  enum State : uint8_t { Idle, Send, Headers, Body, ChunkSize, ChunkData, ChunkCR, ChunkLF, Trailers, RetryConnect };
  State state = Idle;
  WiFiClient plain;
#ifdef ARDUINO_ARCH_ESP8266
  BearSSL::WiFiClientSecure *secure = nullptr;
#else
  NxSecureClient *secure = nullptr;
#endif
  Client *client = nullptr;
  Parser parser;
  Settings settings;
  char buffer[256] = {};
  uint16_t length = 0, sent = 0, headerBytes = 0;
  uint32_t started = 0, lastByte = 0, bodyBytes = 0, chunkRemaining = 0;
  int32_t contentLength = -1;
  uint8_t active = 0, nextSlot = 0;
  bool firstLine = true, chunked = false, longLine = false;

  void begin(uint8_t slot);
  void finish(const char *error = nullptr);
  bool line(char c);
  bool body(char c);
  void publish();
};

static Manager *manager = nullptr;

void Manager::begin(uint8_t slot) {
  active = slot;
  Runtime &r = slots[slot];
  r.lastAttempt = millis();
#ifdef ARDUINO_ARCH_ESP32
  r.tlsError = 0;
#endif
  SUPLA_LOG_INFO("DirectLinks[%u]: start type=%u heap=%lu", slot + 1,
                 static_cast<unsigned>(r.type), static_cast<unsigned long>(ESP.getFreeHeap()));
  load(slot, settings);
  Address address;
  if (!parseAddress(settings.url, address)) { finish(S_DL_INVALID_URL); return; }
  SUPLA_LOG_INFO("DirectLinks[%u]: host=%s port=%u TLS=%u time=%lu", slot + 1,
                 address.host, address.port, address.tls ? 1 : 0,
                 static_cast<unsigned long>(time(nullptr)));
  client = &plain;
  if (address.tls) {
// #if defined(ARDUINO_ARCH_ESP8266) && defined(SUPLA_OLED) && defined(SUPLA_DIRECT_LINKS)
//     SuplaOled::setTlsPaused(true);
// #endif
#ifdef ARDUINO_ARCH_ESP8266
    SUPLA_LOG_INFO("DirectLinks[%u]: before TLS heap=%lu maxBlock=%lu", slot + 1,
                   static_cast<unsigned long>(ESP.getFreeHeap()),
                   static_cast<unsigned long>(ESP.getMaxFreeBlockSize()));
    if (ESP.getFreeHeap() < 8000 || ESP.getMaxFreeBlockSize() < 4000) {
      SUPLA_LOG_WARNING("DirectLinks[%u]: skipping TLS: need heap>=8000 and maxBlock>=4000 before client allocation", slot + 1);
      finish(S_DL_NO_RAM_HTTPS); return;
    }
    if (!secure) secure = new BearSSL::WiFiClientSecure;
    if (!secure) { finish(S_DL_NO_RAM_HTTPS); return; }
    secure->setInsecure();
    secure->setBufferSizes(512, 256);
    SUPLA_LOG_INFO("DirectLinks[%u]: TLS insecure RX=512 TX=256 heap=%lu maxBlock=%lu", slot + 1,
                   static_cast<unsigned long>(ESP.getFreeHeap()),
                   static_cast<unsigned long>(ESP.getMaxFreeBlockSize()));
    if (ESP.getFreeHeap() < 8000 || ESP.getMaxFreeBlockSize() < 4000) {
      SUPLA_LOG_WARNING("DirectLinks[%u]: skipping connect: need heap>=8000 and maxBlock>=4000 after client allocation", slot + 1);
      finish(S_DL_NO_RAM_TLS); return;
    }
#else
#ifdef SUPLA_DIRECT_LINKS_VERIFY_CA
    if (time(nullptr) < 1700000000) { finish(S_DL_WAIT_TIME); return; }
#endif
    if (!secure) secure = new NxSecureClient;
    if (!secure) { finish(S_DL_NO_RAM_HTTPS); return; }
#ifdef SUPLA_DIRECT_LINKS_VERIFY_CA
    secure->setCACert(directLinksCA);
#else
    secure->setInsecure();
#endif
    secure->setHandshakeTimeout(5);
#endif
    client = secure;
  }
  client->setTimeout(5000);
  SUPLA_LOG_INFO("DirectLinks[%u]: connecting", slot + 1);
#ifdef ARDUINO_ARCH_ESP32
  const uint32_t maxBlockBeforeConnect = secure ? ESP.getMaxAllocHeap() : 0;
#endif
  int connected = 0;
  connected = client->connect(address.host, address.port);
  if (!connected) {
#ifdef ARDUINO_ARCH_ESP8266
    if (secure) SUPLA_LOG_WARNING("DirectLinks[%u]: BearSSL error=%d", slot + 1,
                                  secure->getLastSSLError());
#elif defined(ARDUINO_ARCH_ESP32)
    if (secure) {
      char errorText[96];
      r.tlsError = secure->lastError(errorText, sizeof(errorText));
      SUPLA_LOG_WARNING("DirectLinks[%u]: HTTPS connect failed: %d (%s), maxBlockBefore=%lu",
                        slot + 1, r.tlsError, errorText,
                        static_cast<unsigned long>(maxBlockBeforeConnect));
#ifdef SUPLA_ESP_SSLCLIENT
      constexpr int noMemory = NxSecureClient::NoMemory;
#else
      constexpr int noMemory = MBEDTLS_ERR_SSL_ALLOC_FAILED;
#endif
#ifdef CONFIG_IDF_TARGET_ESP32S2
#ifdef SUPLA_ESP_SSLCLIENT
      constexpr int closed = NxSecureClient::EndOfStream;
#else
      constexpr int closed = MBEDTLS_ERR_SSL_CONN_EOF;
#endif
      if (state != RetryConnect && r.tlsError == closed) {
        stop();
        started = millis();
        state = RetryConnect;
        r.status = S_DL_WAITING;
        return;
      }
#endif
      if (r.tlsError == noMemory) {
        finish(S_DL_NO_RAM_TLS);
        return;
      }
    }
#endif
    finish(S_DL_CONN_ERROR); return;
  }
  SUPLA_LOG_INFO("DirectLinks[%u]: connected, sending GET", slot + 1);
  int n = snprintf(buffer, sizeof(buffer),
                   "GET %s HTTP/1.1\r\nHost: %s:%u\r\nAccept: application/json\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n",
                   address.path, address.host, address.port);
  if (n <= 0 || n >= static_cast<int>(sizeof(buffer))) { finish(S_DL_REQ_TOO_LONG); return; }
  length = n;
  sent = 0;
  parser = Parser{r.type};
  headerBytes = 0;
  bodyBytes = 0;
  contentLength = -1;
  chunked = false;
  firstLine = true;
  longLine = false;
  started = lastByte = millis();
  state = Send;
  r.status = S_DL_READING;
}

void Manager::publish() {
  Runtime &r = slots[active];
  if (parser.hasUnit() && (r.type == GeneralMeasurement || r.type == ImpulseCounter)) {
    auto element = static_cast<RemoteMeasurement*>(Supla::Element::getElementByChannelNumber(r.channel->getChannelNumber()));
    if (element) element->setUnitAfterValue(parser.unit, false);
  }
  if (r.meter) {
    r.meter->beginMeasurement();
    const uint8_t phaseCount = r.type == Meter1 ? 1 : parser.phaseCount;
    for (uint8_t i = 0; i < phaseCount; i++) {
      const Phase &p = parser.phases[i];
      if (p.fields & 1) r.meter->setVoltage(i, lround(p.voltage * 100));
      if (p.fields & 2) r.meter->setCurrent(i, static_cast<uint32_t>(round(p.current * 1000)));
      if (p.fields & 4) r.meter->setPowerActive(i, static_cast<int64_t>(round(p.active * 100000)));
      if (p.fields & 8) r.meter->setPowerReactive(i, static_cast<int64_t>(round(p.reactive * 100000)));
      if (p.fields & 16) r.meter->setPowerApparent(i, static_cast<int64_t>(round(p.apparent * 100000)));
      if (p.fields & 32) r.meter->setPowerFactor(i, lround(p.factor * 1000));
      if (p.fields & 64) r.meter->setFwdActEnergy(i, p.energy);
    }
    r.meter->updateChannelValues();
  } else {
    switch (r.type) {
      case Temperature: r.channel->setNewValue(parser.temperature); break;
      case TempHumidity: r.channel->setNewValue(parser.temperature, parser.humidity); break;
      case Pressure:
      case GeneralMeasurement: r.channel->setNewValue(parser.value); break;
      case ImpulseCounter: r.channel->setNewValue(parser.calculatedValue); break;
      case Distance: r.channel->setNewValue(parser.distance); break;
      case Depth: r.channel->setNewValue(parser.depthValue); break;
      default: break;
    }
  }
  r.channel->setStateOnline();
  r.lastSuccess = millis();
  r.succeeded = true;
  r.status = "OK";
}

void Manager::finish(const char *error) {
  Runtime &r = slots[active];
  r.lastAttempt = millis();
  if (!error && !parser.finish(r.type)) error = S_DL_INVALID_JSON;
  if (!error && !parser.connected) {
    error = S_DL_SOURCE_OFFLINE;
    r.channel->setStateOffline();
  }
  if (error) r.status = error;
  else publish();
  SUPLA_LOG_INFO("DirectLinks[%u]: result=%s stage=%u heap=%lu", active + 1,
                 r.status, static_cast<unsigned>(state),
                 static_cast<unsigned long>(ESP.getFreeHeap()));
  if (state != Idle && state != RetryConnect) {
    SUPLA_LOG_INFO("DirectLinks[%u]: body=%lu contentLength=%ld chunked=%u elapsed=%lu ms",
                   active + 1, static_cast<unsigned long>(bodyBytes),
                   static_cast<long>(contentLength), chunked ? 1 : 0,
                   static_cast<unsigned long>(millis() - started));
  }
  stop();
  memset(settings.url, 0, sizeof(settings.url));
  memset(buffer, 0, sizeof(buffer));
}

bool Manager::body(char c) {
  if (++bodyBytes > 32768 || !parser.feed(c)) { finish(S_DL_JSON_TOO_BIG); return false; }
  return true;
}

bool Manager::line(char c) {
  if (++headerBytes > 16384) { finish(S_DL_HEADERS_TOO_LARGE); return false; }
  if (c != '\n') {
    if (length < sizeof(buffer) - 1) buffer[length++] = c;
    else longLine = true;
    return true;
  }
  if (length && buffer[length - 1] == '\r') length--;
  buffer[length] = 0;
  if (state == ChunkSize) {
    char *end = nullptr;
    unsigned long n = strtoul(buffer, &end, 16);
    if (longLine || !length || end == buffer || (*end && *end != ';') || n > 32768 ||
        !((buffer[0] >= '0' && buffer[0] <= '9') || (buffer[0] >= 'a' && buffer[0] <= 'f') ||
          (buffer[0] >= 'A' && buffer[0] <= 'F'))) { finish(S_DL_BAD_CHUNKED); return false; }
    chunkRemaining = n;
    state = n ? ChunkData : Trailers;
  } else if (state == Trailers) {
    if (!length) { finish(); return false; }
  } else if (firstLine) {
    firstLine = false;
    int httpStatus = 0;
    if (length >= 12 && buffer[9] >= '0' && buffer[9] <= '9' &&
        buffer[10] >= '0' && buffer[10] <= '9' && buffer[11] >= '0' && buffer[11] <= '9')
      httpStatus = (buffer[9] - '0') * 100 + (buffer[10] - '0') * 10 + buffer[11] - '0';
    SUPLA_LOG_INFO("DirectLinks[%u]: HTTP status=%d", active + 1, httpStatus);
    if (longLine || (strncmp(buffer, "HTTP/1.1 200", 12) && strncmp(buffer, "HTTP/1.0 200", 12)) ||
        (buffer[12] && buffer[12] != ' ')) { finish(S_DL_EXPECTED_200); return false; }
  } else if (!length) {
    if (chunked && contentLength >= 0) { finish(S_DL_AMBIGUOUS); return false; }
    state = chunked ? ChunkSize : Body;
    if (contentLength == 0) { finish(S_DL_EMPTY); return false; }
  } else if (!strncasecmp(buffer, "Content-Length:", 15)) {
    char *end = nullptr;
    const char *p = buffer + 15;
    for (; *p == ' ' || *p == '\t'; p++) {}
    long n = strtol(p, &end, 10);
    for (; *end == ' ' || *end == '\t'; end++) {}
    if (longLine || *p < '0' || *p > '9' || *end || n < 0 || n > 32768 || contentLength >= 0) {
      finish(S_DL_BAD_LENGTH); return false;
    }
    contentLength = n;
  } else if (!strncasecmp(buffer, "Transfer-Encoding:", 18)) {
    const char *p = buffer + 18;
    for (; *p == ' ' || *p == '\t'; p++) {}
    if (longLine || chunked || strcasecmp(p, "chunked")) { finish(S_DL_BAD_ENCODING); return false; }
    chunked = true;
  } else if (!strncasecmp(buffer, "Content-Encoding:", 17)) {
    const char *p = buffer + 17;
    for (; *p == ' ' || *p == '\t'; p++) {}
    if (longLine || strcasecmp(p, "identity")) { finish(S_DL_COMPRESSION); return false; }
  }
  length = 0;
  longLine = false;
  return true;
}

void Manager::iterateAlways() {
  if (restartRequired) return;
  uint32_t now = millis();
  for (uint8_t i = 0; i < SlotCount; i++) {
    Runtime &r = slots[i];
    if (r.channel && r.succeeded && static_cast<uint32_t>(now - r.lastSuccess) >= r.interval * 3000UL) {
      r.channel->setStateOffline();
      r.status = S_DL_OUTDATED;
    }
  }
  if (!Supla::Network::IsReady()) {
    static uint32_t lastNetworkLog = 0;
    if (!lastNetworkLog || static_cast<uint32_t>(now - lastNetworkLog) >= 30000) {
      SUPLA_LOG_INFO("DirectLinks: waiting for network");
      lastNetworkLog = now ? now : 1;
    }
    if (state != Idle) finish(S_DL_NO_NETWORK);
    return;
  }
#ifdef CONFIG_IDF_TARGET_ESP32S2
  if (state == RetryConnect) {
    if (now - started >= TlsRetryDelayMs) begin(active);
    return;
  }
#endif
  if (state == Idle) {
    for (uint8_t n = 0; n < SlotCount; n++) {
      uint8_t i = (nextSlot + n) % SlotCount;
      Runtime &r = slots[i];
      if (r.channel && static_cast<uint32_t>(now - r.lastAttempt) >= r.interval * 1000UL) {
        nextSlot = (i + 1) % SlotCount;
        begin(i);
        return;
      }
    }
    return;
  }
  if (static_cast<uint32_t>(now - started) > 15000 || static_cast<uint32_t>(now - lastByte) > 5000) {
    finish(S_DL_TIMEOUT); return;
  }
  if (state == Send) {
    size_t count = length - sent;
    if (count > 128) count = 128;
    size_t written = client->write(reinterpret_cast<const uint8_t *>(buffer + sent), count);
    sent += written;
    if (written) lastByte = millis();
    if (sent == length) { state = Headers; length = 0; }
    return;
  }
#ifdef CONFIG_IDF_TARGET_ESP32S2
  auto *received = reinterpret_cast<uint8_t *>(settings.url);
  const int available = client->available();
  constexpr int capacity = sizeof(settings.url);
  const int bytes = available > 0
                        ? client->read(received, available < capacity ? available : capacity)
                        : 0;
  if (bytes > 0) lastByte = millis();
  for (int count = 0; count < bytes; count++) {
    const char c = received[count];
#else
  for (uint16_t count = 0; count < 256 && client->available(); count++) {
    int value = client->read();
    if (value < 0) break;
    lastByte = millis();
    char c = value;
#endif
    switch (state) {
      case Headers: case ChunkSize: case Trailers:
        if (!line(c)) return;
        break;
      case Body:
        if (!body(c)) return;
        if (contentLength >= 0 && bodyBytes == static_cast<uint32_t>(contentLength)) { finish(); return; }
        break;
      case ChunkData:
        if (!body(c)) return;
        if (--chunkRemaining == 0) state = ChunkCR;
        break;
      case ChunkCR:
        if (c != '\r') { finish(S_DL_BAD_CHUNKED); return; }
        state = ChunkLF;
        break;
      case ChunkLF:
        if (c != '\n') { finish(S_DL_BAD_CHUNKED); return; }
        state = ChunkSize;
        break;
      default: break;
    }
  }
  if (!client->available() && !client->connected()) {
    if (state == Body && contentLength < 0) finish();
    else finish(S_DL_INCOMPLETE);
  }
}

class Page : public Supla::CustomHtmlElement {
 public:
  Page() : CustomHtmlElement("/direct-links", Supla::HTML_SECTION_BUTTON_AFTER) {}
  void send(Supla::WebSender *sender) override {
    sender->tag("button")
        .attr("type", "button")
        .attr("onclick", "location.href='/direct-links'")
        .body(flashText(sender, PSTR(S_DIRECT_LINKS)));
  }
  void sendCustom(Supla::WebSender *sender) override;
  bool handleResponse(const char *key, const char *value) override;
  void onProcessingEnd() override;

 private:
  Settings pending;
  int8_t editing = -1;
  bool invalid = false;
};

void Page::sendCustom(Supla::WebSender *sender) {
  Supla::sendFlash(sender, PSTR("<div class='box'><h3>" S_DL_SENSORS "</h3>"
      "<p>" S_DL_CHANGES_HINT "</p>"));
#ifdef SUPLA_DIRECT_LINKS_VERIFY_CA
  Supla::sendFlash(sender, PSTR("<p>" S_DL_HTTPS_CA "</p></div>"));
#else
  Supla::sendFlash(sender, PSTR("<p>" S_DL_HTTPS_NOVERIFY "</p></div>"));
#endif
  for (uint8_t i = 0; i < SlotCount; i++) {
    Settings s;
    load(i, s);
    char key[16], label[80];
    SUPLA_WEB_SNPRINTF(label, sizeof(label), S_DL_SOURCE_FMT, i + 1, FirstChannel + i);
    auto form = sender->tag("form");
    form.attr("class", "box").attr("method", "POST").attr("action", "/direct-links").close();
    sender->tag("h3").body(label);
    snprintf(key, sizeof(key), "dl%u_url", i);
    sender->labeledField(key, "Direct Link", [&]() {
      sender->voidTag("input").attr("type", "url").attr("name", key).attr("id", key)
          .attr("maxlength", 255).attr("value", s.url).attr("autocomplete", "off");
    });
    snprintf(key, sizeof(key), "dl%u_type", i);
    labeledFieldP(sender, key, PSTR(S_MEASUREMENT_TYPE), [&]() {
      sender->selectInput(key, key, [&]() {
        selectOptionP(sender, Temperature, PSTR(S_TEMPERATURE), s.type == Temperature);
        selectOptionP(sender, TempHumidity, PSTR(S_TEMP_HUMIDITY), s.type == TempHumidity);
        selectOptionP(sender, Pressure, PSTR(S_PRESSURE), s.type == Pressure);
        selectOptionP(sender, Meter1, PSTR(S_METER_1F), s.type == Meter1);
        selectOptionP(sender, Meter3, PSTR(S_METER_3F), s.type == Meter3);
        selectOptionP(sender, Distance, PSTR(S_DISTANCE), s.type == Distance);
        selectOptionP(sender, Depth, PSTR(S_DEPTH), s.type == Depth);
        selectOptionP(sender, GeneralMeasurement, PSTR(S_GENERAL_MEASUREMENT), s.type == GeneralMeasurement);
        selectOptionP(sender, ImpulseCounter, PSTR(S_DL_IMPULSE_COUNTER), s.type == ImpulseCounter);
      });
    });
    snprintf(key, sizeof(key), "dl%u_interval", i);
    labeledFieldP(sender, key, PSTR(S_READ_INTERVAL), [&]() {
      sender->numberInput(key, key, {15, 3600, s.interval, 1});
    });
    snprintf(key, sizeof(key), "dl%u_enabled", i);
    labeledFieldP(sender, key, PSTR(S_STATE), [&]() {
      sender->voidTag("input")
          .attr("type", "hidden")
          .attr("name", key)
          .attr("value", "0")
          .finish();
      sender->tag("label").body([&]() {
        sender->tag("span").attr("class", "switch").body([&]() {
          sender->checkboxInput(key, key, s.enabled, "1");
          sender->tag("span").attr("class", "slider").body("");
        });
      });
    }, "form-field right-checkbox");
    Supla::sendFlash(sender, PSTR("<p>" S_STATUS ": "));
    sender->send(restartRequired ? S_RESTART_REQUIRED_SHORT : slots[i].status);
#ifdef ARDUINO_ARCH_ESP32
    if (!restartRequired && slots[i].tlsError) {
      SUPLA_WEB_SNPRINTF(label, sizeof(label), " (%d)", slots[i].tlsError);
      sender->send(label);
    }
#endif
    if (slots[i].succeeded) {
      SUPLA_WEB_SNPRINTF(label, sizeof(label), S_DL_LAST_OK_FMT,
               static_cast<unsigned long>((millis() - slots[i].lastSuccess) / 1000));
      sender->send(label);
    }
    Supla::sendFlash(sender, PSTR("</p>"));
    sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_SAVE)));
    form.end();
  }
}

bool Page::handleResponse(const char *key, const char *value) {
  if (strncmp(key, "dl", 2) || key[2] < '0' || key[2] >= '0' + SlotCount || key[3] != '_') return false;
  uint8_t slot = key[2] - '0';
  if (editing < 0) { editing = slot; invalid = false; load(slot, pending); }
  if (editing != slot) { invalid = true; return true; }
  const char *field = key + 4;
  if (!strcmp(field, "url")) {
    if (strlen(value) >= sizeof(pending.url)) invalid = true;
    else memcpy(pending.url, value, strlen(value) + 1);
  } else {
    char *end = nullptr;
    long n = strtol(value, &end, 10);
    if (!*value || *end || n < 0 || n > 3600) { invalid = true; return true; }
    if (!strcmp(field, "type")) {
      if (n < Temperature || n > ImpulseCounter) invalid = true;
      else pending.type = n;
    } else if (!strcmp(field, "interval")) {
      if (n < 15) invalid = true;
      else pending.interval = n;
    } else if (!strcmp(field, "enabled")) {
      if (n > 1) invalid = true;
      else pending.enabled = n;
    } else invalid = true;
  }
  return true;
}

void Page::onProcessingEnd() {
  if (editing < 0) return;
  Address address;
  if (pending.url[0] && !parseAddress(pending.url, address)) invalid = true;
  if (!pending.url[0]) pending = Settings{};
  if (invalid) WebMessage::error(PSTR(S_DL_INVALID_SAVE));
  else {
    auto cfg = Supla::Storage::ConfigInstance();
    char key[12];
    storageKey(editing, key, sizeof(key));
    if (cfg && cfg->setBlob(key, reinterpret_cast<const char *>(&pending), sizeof(pending))) {
      cfg->saveWithDelay(1000);
      restartRequired = true;
      WebMessage::requireRestart();
      if (manager) manager->stop();
      for (uint8_t i = 0; i < SlotCount; i++)
        if (slots[i].channel) slots[i].channel->setStateOffline();
      WebMessage::success(PSTR(S_DL_SAVED));
    } else WebMessage::error(PSTR(S_DL_SAVE_FAILED));
  }
  memset(pending.url, 0, sizeof(pending.url));
  editing = -1;
  invalid = false;
}

}  // namespace DirectLinks

void setupDirectLinks() {
  using namespace DirectLinks;
  new Page;
  for (uint8_t i = 0; i < SlotCount; i++) {
    Settings s;
    load(i, s);
    SUPLA_LOG_INFO("DirectLinks[%u]: config enabled=%u URL_present=%u type=%u interval=%u",
                   i + 1, s.enabled, s.url[0] ? 1 : 0, s.type, s.interval);
    if (!s.enabled || !s.url[0]) continue;
    Runtime &r = slots[i];
    if (!isSuplaChannelRangeAvailable(FirstChannel + i, 1)) { r.status = S_DL_CHANNEL_CONFLICT; continue; }
    if (!manager) manager = new Manager;
    if (!manager) { r.status = S_DL_NO_RAM; continue; }
    r.type = static_cast<Type>(s.type);
    r.interval = s.interval;
    Supla::Element *created = nullptr;
    if (r.type == Meter1 || r.type == Meter3) {
      r.meter = new RemoteMeter(r.type == Meter1);
      created = r.meter;
      if (r.meter) r.channel = r.meter->getChannel();
    } else if (r.type == GeneralMeasurement || r.type == ImpulseCounter) {
      auto element = new RemoteMeasurement;
      created = element;
      if (element) r.channel = element->getChannel();
    } else {
      auto element = new Supla::ChannelElement(FirstChannel + i);
      created = element;
      if (element) r.channel = element->getChannel();
      if (r.channel) {
        switch (r.type) {
          case Temperature:
            r.channel->setType(SUPLA_CHANNELTYPE_THERMOMETER);
            r.channel->setDefaultFunction(SUPLA_CHANNELFNC_THERMOMETER);
            r.channel->setNewValue(-275.0);
            break;
          case TempHumidity:
            r.channel->setType(SUPLA_CHANNELTYPE_HUMIDITYANDTEMPSENSOR);
            r.channel->setDefaultFunction(SUPLA_CHANNELFNC_HUMIDITYANDTEMPERATURE);
            r.channel->setNewValue(-275.0, -1.0);
            break;
          case Pressure:
            r.channel->setType(SUPLA_CHANNELTYPE_PRESSURESENSOR);
            r.channel->setDefaultFunction(SUPLA_CHANNELFNC_PRESSURESENSOR);
            r.channel->setNewValue(-1.0);
            break;
          default:
            r.channel->setType(SUPLA_CHANNELTYPE_DISTANCESENSOR);
            r.channel->setDefaultFunction(r.type == Depth ? SUPLA_CHANNELFNC_DEPTHSENSOR : SUPLA_CHANNELFNC_DISTANCESENSOR);
            r.channel->setNewValue(-1.0);
            break;
        }
      }
    }
    if (!r.channel) { r.status = S_DL_NO_RAM_CHANNEL; continue; }
    if (!r.channel->setChannelNumber(FirstChannel + i)) {
      delete created;
      r.channel = nullptr;
      r.meter = nullptr;
      r.status = S_DL_CANNOT_CREATE;
      continue;
    }
    r.channel->setStateOffline();
    r.lastAttempt = millis() - r.interval * 1000UL + 5000 + i * 2000;
    r.status = S_DL_WAITING;
    SUPLA_LOG_INFO("DirectLinks[%u]: ready channel=%u", i + 1, FirstChannel + i);
  }
}
#endif
