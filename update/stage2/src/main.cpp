/*
 * ESP8285 1 MiB recovery-only Stage2 downloader.
 *
 * This program intentionally has no independent OTA format. The main
 * firmware owns ota_contract.h and writes the only accepted record. It is
 * never installed automatically because a 1 MiB part cannot preserve the
 * main image, a full staging image, and LittleFS simultaneously.
 */
#include <Arduino.h>
#ifdef SUPLA_STAGE2_RECOVERY
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <Update.h>
#endif
extern "C" {
#include <c_types.h>
#include <lwip/ip_addr.h>
#include <espconn.h>
#include <spi_flash.h>
#include <user_interface.h>
}
#include <eboot_command.h>

#include "../../../src/src/update/ota_contract.h"

// Checked by the Stage2 build size check; Stage2 must never stage over itself.

static OtaStage2Settings settings;
static struct espconn connection;
static esp_tcp tcp;
static os_timer_t timeout_timer;
static uint8_t header[OTA_STAGE2_HTTP_HEADER_LIMIT];
static uint16_t header_used;
static uint8_t sector_buffer[OTA_STAGE2_FLASH_SECTOR_SIZE] __attribute__((aligned(4)));
static uint16_t sector_used;
static uint32_t content_length;
static uint32_t received;
static uint32_t stage_start;
static uint32_t write_address;
static bool headers_done;
static bool failed;
static bool download_started;
static ip_addr_t dns_address;
static char builder_host[OTA_STAGE2_BUILDER_URL_SIZE];
static char builder_path[OTA_STAGE2_BUILDER_URL_SIZE + OTA_STAGE2_OPTIONS_HASH_SIZE + 32];
static uint16_t builder_port;
static bool tcp_connected;
static uint8_t failure_count;

#ifdef SUPLA_STAGE2_RECOVERY
static ESP8266WebServer recovery_server(80);
static bool recovery_mode;
static bool recovery_upload_started;
static char recovery_reason[64];

static void send_recovery_page() {
  recovery_server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  recovery_server.send(200, "text/html", "");
  recovery_server.sendContent_P(PSTR("<!doctype html><html><head><meta name=viewport content='width=device-width,initial-scale=1'><title>Supla recovery</title></head><body><h3>Supla Stage2 recovery</h3><p>"));
  recovery_server.sendContent(recovery_reason);
  recovery_server.sendContent_P(PSTR("</p><form method=POST action=/update enctype='multipart/form-data'><input type=file name=firmware accept='.bin' required><button type=submit>Upload firmware</button></form></body></html>"));
}

static void handle_recovery_upload() {
  HTTPUpload &upload = recovery_server.upload();
  switch (upload.status) {
    case UPLOAD_FILE_START: {
      recovery_upload_started = false;
      uint32_t free_space = ESP.getFreeSketchSpace();
      if (free_space > OTA_STAGE2_FLASH_SECTOR_SIZE &&
          Update.begin((free_space - OTA_STAGE2_FLASH_SECTOR_SIZE) & 0xFFFFF000UL)) {
        recovery_upload_started = true;
      }
      break;
    }
    case UPLOAD_FILE_WRITE:
      if (recovery_upload_started && Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
        Update.end();
        recovery_upload_started = false;
      }
      break;
    case UPLOAD_FILE_END:
      if (recovery_upload_started && Update.end(true)) {
        recovery_server.send(200, "text/plain", "Firmware uploaded. Rebooting...");
        system_restart();
      }
      recovery_upload_started = false;
      break;
    case UPLOAD_FILE_ABORTED:
      if (recovery_upload_started) Update.end();
      recovery_upload_started = false;
      break;
    default:
      break;
  }
}

static void start_recovery(const char *reason) {
  if (recovery_mode) return;
  recovery_mode = true;
  snprintf(recovery_reason, sizeof(recovery_reason), "%s", reason);
  uint8_t mac[6];
  wifi_get_macaddr(SOFTAP_IF, mac);
  char ssid[24];
  snprintf(ssid, sizeof(ssid), "Supla-Recovery-%02X%02X", mac[4], mac[5]);
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  WiFi.softAP(ssid);
  recovery_server.on("/", HTTP_GET, send_recovery_page);
  recovery_server.on("/update", HTTP_POST, []() {
    if (!recovery_upload_started) recovery_server.send(500, "text/plain", "Firmware update failed");
  }, handle_recovery_upload);
  recovery_server.onNotFound(send_recovery_page);
  recovery_server.begin();
  Serial.print(F("Recovery AP started: "));
  Serial.println(ssid);
  Serial.println(F("Recovery page: http://192.168.4.1/"));
}
#endif

static_assert(OTA_STAGE2_APP_AREA_END <= OTA_STAGE2_EEPROM_FLASH_OFFSET,
              "Stage2 application area overlaps EEPROM");
static_assert(OTA_STAGE2_EEPROM_FLASH_OFFSET < OTA_STAGE2_RF_CAL_FLASH_OFFSET,
              "Stage2 EEPROM overlaps RF calibration");
static_assert(OTA_STAGE2_RF_CAL_FLASH_OFFSET < OTA_STAGE2_SDK_FLASH_OFFSET,
              "Stage2 RF calibration overlaps SDK data");

static uint32_t align_up(uint32_t value) {
  return (value + OTA_STAGE2_FLASH_SECTOR_SIZE - 1) & ~(OTA_STAGE2_FLASH_SECTOR_SIZE - 1);
}

static void fail(const char *reason) {
  if (failed) return;
  failed = true;
  ++failure_count;
  os_timer_disarm(&timeout_timer);
  if (tcp_connected) espconn_disconnect(&connection);
  Serial.print(F("Stage2 recovery stopped: "));
  Serial.println(reason);
  Serial.print(F("Stage2 failure count: "));
  Serial.println(failure_count);
#ifdef SUPLA_STAGE2_RECOVERY
  start_recovery(reason);
#else
  Serial.println(F("Recovery mode is stopped; power-cycle will not be retried automatically."));
#endif
}

static void connect_timeout(void *) {
  fail("WiFi connection timeout");
}

static bool exact_nul_terminated(const char *value, uint32_t size, uint32_t *length) {
  for (uint32_t i = 0; i < size; ++i) {
    if (value[i] == '\0') {
      *length = i;
      return true;
    }
  }
  return false;
}

static bool option_hash_is_valid() {
  uint32_t length;
  if (!exact_nul_terminated(settings.options_hash, sizeof(settings.options_hash), &length) || length != 32) return false;
  for (uint32_t i = 0; i < length; ++i) {
    char value = settings.options_hash[i];
    if (!((value >= '0' && value <= '9') || (value >= 'a' && value <= 'f') ||
          (value >= 'A' && value <= 'F'))) return false;
  }
  return true;
}

static bool verify_flash_size() {
  uint32_t flash_id = spi_flash_get_id();
  uint8_t capacity = static_cast<uint8_t>((flash_id >> 16) & 0xffU);
  if (capacity < 20 || capacity > 24) return false;
  uint32_t size = 1UL << capacity;
  Serial.print(F("Detected flash size: ")); Serial.println(size);
  return size == OTA_STAGE2_FLASH_SIZE_BYTES;
}

static bool parse_builder_url() {
  uint32_t url_length;
  if (!exact_nul_terminated(settings.builder_url, sizeof(settings.builder_url), &url_length) || url_length < 8 ||
      memcmp(settings.builder_url, "http://", 7) != 0) return false;
  const char *authority = settings.builder_url + 7;
  const char *slash = strchr(authority, '/');
  const char *colon = strchr(authority, ':');
  if (colon && slash && colon > slash) colon = nullptr;
  size_t host_length = colon ? static_cast<size_t>(colon - authority) : slash ? static_cast<size_t>(slash - authority) : strlen(authority);
  if (!host_length || host_length >= sizeof(builder_host)) return false;
  memcpy(builder_host, authority, host_length);
  builder_host[host_length] = '\0';
  builder_port = 80;
  if (colon) {
    char *end = nullptr;
    unsigned long port = strtoul(colon + 1, &end, 10);
    if (!end || end == colon + 1 || port == 0 || port > 65535 || (slash && end != slash)) return false;
    builder_port = static_cast<uint16_t>(port);
  }
  const char *path = slash ? slash : "/";
  const char *separator = strchr(path, '?') ? "&" : "?";
  int written = snprintf(builder_path, sizeof(builder_path), "%s%sfirmware=%s&type=bin", path, separator, settings.options_hash);
  return written > 0 && static_cast<size_t>(written) < sizeof(builder_path);
}

static bool parse_headers() {
  header[header_used] = 0;
  if (header_used < 12 || memcmp(header, "HTTP/1.", 7) != 0 || header[9] != '2' || header[10] != '0' || header[11] != '0') return false;
  const char *content = strstr(reinterpret_cast<const char *>(header), "Content-Length:");
  if (!content) return false;
  const char *value = content + 15;
  while (*value == ' ' || *value == '\t') ++value;
  uint32_t length = 0;
  if (*value < '0' || *value > '9') return false;
  while (*value >= '0' && *value <= '9') {
    uint32_t digit = static_cast<uint32_t>(*value++ - '0');
    if (length > (0xFFFFFFFFUL - digit) / 10UL) return false;
    length = length * 10UL + digit;
  }
  if (*value != '\r' && *value != '\n') return false;
  const uint32_t max_image_size = OTA_STAGE2_APP_AREA_END - OTA_STAGE2_LOADER_IMAGE_END;
  if (length < OTA_STAGE2_MIN_IMAGE_SIZE || length > max_image_size) return false;
  content_length = length;
  stage_start = OTA_STAGE2_APP_AREA_END - align_up(content_length);
  if (stage_start < OTA_STAGE2_LOADER_IMAGE_END || stage_start + align_up(content_length) != OTA_STAGE2_APP_AREA_END) return false;
  write_address = stage_start;
  return true;
}

static bool flush_sector(bool final) {
  if (!sector_used || (!final && sector_used != OTA_STAGE2_FLASH_SECTOR_SIZE)) return true;
  uint16_t write_size = sector_used;
  while (sector_used & 3) sector_buffer[sector_used++] = 0xff;
  if (final) {
    while (sector_used < OTA_STAGE2_FLASH_SECTOR_SIZE) sector_buffer[sector_used++] = 0xff;
    write_size = OTA_STAGE2_FLASH_SECTOR_SIZE;
  }
  if (spi_flash_erase_sector(write_address / OTA_STAGE2_FLASH_SECTOR_SIZE) != SPI_FLASH_RESULT_OK ||
      spi_flash_write(write_address, reinterpret_cast<uint32_t *>(sector_buffer), write_size) != SPI_FLASH_RESULT_OK) return false;
  write_address += write_size;
  sector_used = 0;
  system_soft_wdt_feed();
  return true;
}

static bool accept_body(const uint8_t *data, uint16_t length) {
  while (length) {
    uint16_t chunk = OTA_STAGE2_FLASH_SECTOR_SIZE - sector_used;
    if (chunk > length) chunk = length;
    if (received + chunk > content_length) return false;
    memcpy(sector_buffer + sector_used, data, chunk);
    sector_used += chunk;
    received += chunk;
    data += chunk;
    length -= chunk;
    if (sector_used == OTA_STAGE2_FLASH_SECTOR_SIZE && !flush_sector(false)) return false;
  }
  return true;
}

struct ImageHeader { uint8_t magic, segments, mode, size_freq; uint32_t entry; } __attribute__((packed));
struct SegmentHeader { uint32_t address, size; } __attribute__((packed));

static bool validate_image() {
  ImageHeader image __attribute__((aligned(4)));
  SegmentHeader segment __attribute__((aligned(4)));
  uint32_t position = OTA_STAGE2_IMAGE_HEADER_OFFSET + sizeof(image);
  bool has_irom = false;
  if (content_length < OTA_STAGE2_MIN_IMAGE_SIZE ||
      spi_flash_read(stage_start + OTA_STAGE2_IMAGE_HEADER_OFFSET, reinterpret_cast<uint32_t *>(&image), sizeof(image)) != SPI_FLASH_RESULT_OK ||
      image.magic != 0xe9 || image.segments == 0 || image.segments > 16 || (image.size_freq >> 4) != 2 ||
      image.entry < 0x40100000UL || image.entry >= 0x40108000UL) return false;
  for (uint8_t i = 0; i < image.segments; ++i) {
    if (position > content_length - sizeof(segment) ||
        spi_flash_read(stage_start + position, reinterpret_cast<uint32_t *>(&segment), sizeof(segment)) != SPI_FLASH_RESULT_OK) return false;
    position += sizeof(segment);
    if (!segment.size || segment.size > content_length - position) return false;
    if (segment.address >= 0x40200000UL && segment.address < 0x40300000UL) {
      uint32_t flash_offset = segment.address - 0x40200000UL;
      if (flash_offset >= OTA_STAGE2_APP_AREA_END || segment.size > OTA_STAGE2_APP_AREA_END - flash_offset) return false;
      has_irom = true;
    }
    else if (!((segment.address >= 0x3ffe8000UL && segment.address <= 0x3fffffffUL && segment.size <= 0x40000000UL - segment.address) ||
               (segment.address >= 0x40100000UL && segment.address < 0x40108000UL && segment.size <= 0x40108000UL - segment.address))) return false;
    position += segment.size;
  }
  return has_irom && position < content_length;
}

static void finish_if_complete() {
  if (received != content_length) return;
  if (!flush_sector(true)) { fail("flash write failed"); return; }
  if (!validate_image()) { fail("invalid ESP image"); return; }
  eboot_command command;
  memset(&command, 0, sizeof(command));
  command.action = ACTION_COPY_RAW;
  command.args[0] = stage_start;
  command.args[1] = 0;
  command.args[2] = align_up(content_length);
  eboot_command_write(&command);
  system_restart();
}

static void on_receive(void *, char *data, unsigned short length) {
  uint16_t offset = 0;
  if (failed) return;
  if (!headers_done) {
    while (offset < length && header_used < OTA_STAGE2_HTTP_HEADER_LIMIT - 1) {
      header[header_used++] = static_cast<uint8_t>(data[offset++]);
      if (header_used >= 4 && memcmp(header + header_used - 4, "\r\n\r\n", 4) == 0) { headers_done = parse_headers(); break; }
    }
    if (!headers_done) { if (header_used >= OTA_STAGE2_HTTP_HEADER_LIMIT - 1) fail("invalid HTTP headers"); return; }
  }
  if (!accept_body(reinterpret_cast<const uint8_t *>(data) + offset, length - offset)) { fail("download write failed"); return; }
  os_timer_disarm(&timeout_timer);
  os_timer_arm(&timeout_timer, OTA_STAGE2_RECEIVE_TIMEOUT_MS, 0);
  finish_if_complete();
}

static void on_disconnect(void *) {
  tcp_connected = false;
  if (!failed && received != content_length) fail("download truncated");
}
static void on_connect(void *) {
  tcp_connected = true;
  static char request[OTA_STAGE2_BUILDER_URL_SIZE + OTA_STAGE2_OPTIONS_HASH_SIZE + 128];
  int length = snprintf(request, sizeof(request), "GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n", builder_path, builder_host);
  if (length <= 0 || static_cast<size_t>(length) >= sizeof(request) || espconn_sent(&connection, reinterpret_cast<uint8_t *>(request), length) != ESPCONN_OK) { fail("HTTP request failed"); return; }
  os_timer_disarm(&timeout_timer);
  os_timer_arm(&timeout_timer, OTA_STAGE2_RECEIVE_TIMEOUT_MS, 0);
}
static void on_dns(const char *, ip_addr_t *ip, void *) {
  if (!ip) { fail("DNS failed"); return; }
  tcp.remote_ip[0] = ip->addr & 0xff; tcp.remote_ip[1] = (ip->addr >> 8) & 0xff;
  tcp.remote_ip[2] = (ip->addr >> 16) & 0xff; tcp.remote_ip[3] = (ip->addr >> 24) & 0xff;
  tcp.remote_port = builder_port;
  if (espconn_connect(&connection) != ESPCONN_OK) fail("TCP connection failed");
}
static void start_download() {
  memset(&connection, 0, sizeof(connection)); memset(&tcp, 0, sizeof(tcp));
  connection.type = ESPCONN_TCP; connection.proto.tcp = &tcp;
  espconn_regist_connectcb(&connection, on_connect); espconn_regist_recvcb(&connection, on_receive); espconn_regist_disconcb(&connection, on_disconnect);
  err_t result = espconn_gethostbyname(&connection, builder_host, &dns_address, on_dns);
  if (result == ESPCONN_OK) on_dns(nullptr, &dns_address, nullptr);
  else if (result != ESPCONN_INPROGRESS) fail("DNS start failed");
}

void setup() {
  uint32_t length;
  Serial.println(F("Stage2 recovery updater starting"));
  if (spi_flash_read(OTA_STAGE2_SETTINGS_FLASH_OFFSET, reinterpret_cast<uint32_t *>(&settings), sizeof(settings)) != SPI_FLASH_RESULT_OK) {
    fail("cannot read main OTA contract");
    return;
  }
  if (!otaStage2RequiredFieldsAreValid(&settings)) {
    fail("invalid main OTA contract: magic/size/CRC/fields");
    return;
  }
  if (!(settings.flags & OTA_STAGE2_FLAG_RECOVERY_ONLY)) {
    fail("recovery-only flag is required to protect LittleFS");
    return;
  }
  if (!settings.options_hash[0]) {
#ifdef SUPLA_STAGE2_RECOVERY
    start_recovery("manual recovery requested");
#else
    fail("missing Builder options hash");
#endif
    return;
  }
  if (strcmp(settings.board_id, OTA_STAGE2_TARGET_BOARD_ID) != 0 ||
      strcmp(settings.profile_id, OTA_STAGE2_TARGET_PROFILE_ID) != 0) {
    fail("board/profile mismatch");
    return;
  }
  if (!exact_nul_terminated(settings.ssid, sizeof(settings.ssid), &length) || !length ||
      !exact_nul_terminated(settings.password, sizeof(settings.password), &length) ||
      !exact_nul_terminated(settings.options_hash, sizeof(settings.options_hash), &length) ||
      !option_hash_is_valid() ||
      !parse_builder_url()) {
    fail("invalid required OTA fields");
    return;
  }
  Serial.print(F("Builder: ")); Serial.println(settings.builder_url);
  Serial.println(F("WARNING: this is recovery-only; the 64 KiB LittleFS region cannot be preserved on 1 MiB flash."));
  if (!verify_flash_size()) {
    fail("unsupported flash size; expected 1 MiB");
    return;
  }
  wifi_station_set_auto_connect(0); wifi_set_opmode_current(STATION_MODE);
  struct station_config config; memset(&config, 0, sizeof(config));
  memcpy(config.ssid, settings.ssid, sizeof(settings.ssid)); memcpy(config.password, settings.password, sizeof(settings.password));
  wifi_station_set_config_current(&config); wifi_station_connect();
  os_timer_setfn(&timeout_timer, connect_timeout, nullptr);
  os_timer_arm(&timeout_timer, OTA_STAGE2_CONNECT_TIMEOUT_MS, 0);
}

void loop() {
#ifdef SUPLA_STAGE2_RECOVERY
  if (recovery_mode) {
    recovery_server.handleClient();
    return;
  }
#endif
  if (!failed && !download_started && wifi_station_get_connect_status() == STATION_GOT_IP) {
    download_started = true;
    start_download();
  }
}
