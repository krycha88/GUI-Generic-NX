/*
 * ESP8285 1 MiB recovery-only Stage2 downloader.
 *
 * This program intentionally has no independent OTA format. Both firmware
 * stages share ota_contract.h and the main firmware writes the record. The
 * temporary image is staged below LittleFS so configuration survives when
 * the downloaded image fits in that reduced area.
 */
#include <Arduino.h>
extern "C" {
#include <c_types.h>
#include <lwip/ip_addr.h>
#include <lwip/tcp.h>
// espconn.h and lwIP2 dns.h both declare dns_found_callback with different
// signatures; keep the SDK one under its own name.
#define dns_found_callback espconn_dns_found_callback
#include <espconn.h>
#undef dns_found_callback
#include <spi_flash.h>
#include <user_interface.h>
}
#include <eboot_command.h>

#include "ota_contract.h"

#ifndef SUPLA_STAGE2_DEBUG
// Compile every UART diagnostic out of the recovery image. The methods are
// inline no-ops, so their arguments (including log strings) are eliminated.
class Stage2NullSerial {
 public:
  template <typename T> void begin(const T &) {}
  template <typename T> void print(const T &) {}
  template <typename T, typename U> void print(const T &, const U &) {}
  void println() {}
  template <typename T> void println(const T &) {}
  template <typename T, typename U> void println(const T &, const U &) {}
  size_t write(const uint8_t *, size_t) { return 0; }
};
static Stage2NullSerial stage2_null_serial;
#define Serial stage2_null_serial

// lwIP prints its diagnostics through printf; without UART output this only
// pulls newlib stdio (~6 KiB) into the image.
extern "C" int printf(const char *, ...) { return 0; }
#endif

// Stage2 is built without exceptions. The core registers unwind tables at
// startup, which links libgcc's unwinder (~4 KiB) for nothing.
extern "C" void __register_frame_info(const void *, void *) {}

// Appends text to a NUL terminated buffer; false when it does not fit.
static bool append_text(char *out, size_t size, size_t *used, const char *text) {
  while (*text) {
    if (*used + 1 >= size) {
      out[*used] = '\0';
      return false;
    }
    out[(*used)++] = *text++;
  }
  out[*used] = '\0';
  return true;
}

// Checked by the Stage2 build size check; Stage2 must never stage over itself.

// spi_flash_read() requires a 4-byte aligned destination.
static OtaStage2Settings settings __attribute__((aligned(4)));
// espconn never releases a closed client connection with the Arduino core,
// so the WebGui download after a failed firmware download needs its own one.
static struct espconn connections[2];
static esp_tcp tcp_blocks[2];
static struct espconn *connection = &connections[0];
static esp_tcp *tcp = &tcp_blocks[0];
static os_timer_t timeout_timer;
static os_timer_t activity_led_timer;
// Builder responses behind a reverse proxy can exceed the historical 512 B
// header limit. This is RAM only; it does not enlarge the Stage2 flash image
// or alter the EEPROM contract.
static const uint16_t STAGE2_HTTP_HEADER_BUFFER_SIZE = 2048;
static uint8_t header[STAGE2_HTTP_HEADER_BUFFER_SIZE];
static uint16_t header_used;
static uint8_t sector_buffer[OTA_STAGE2_FLASH_SECTOR_SIZE] __attribute__((aligned(4)));
static uint16_t sector_used;
static uint32_t content_length;
static uint32_t received;
// End of the temporary download area. On 1 MiB parts staging must stop before
// LittleFS; on larger chips it is placed above the target's first MiB.
static uint32_t stage_storage_end = OTA_STAGE2_FILESYSTEM_START;
static uint32_t stage_storage_start = OTA_STAGE2_LOADER_IMAGE_END;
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
static bool recovery_update_attempted;
static int8_t last_wifi_status = -1;
static bool activity_led_configured;
static bool activity_led_on;
#ifndef SUPLA_STAGE2_RECOVERY
static bool installing_webgui_updater;
static const char webgui_updater_path[] = "/files/Stage2FirmwareUpdaterWebGui.bin.gz";
#endif

#ifdef SUPLA_STAGE2_RECOVERY
static bool recovery_mode;
static char recovery_reason[64];
static void start_recovery(const char *reason);
#endif

static_assert(OTA_STAGE2_APP_AREA_END <= OTA_STAGE2_EEPROM_FLASH_OFFSET,
              "Stage2 application area overlaps EEPROM");
static_assert(OTA_STAGE2_LOADER_IMAGE_END < OTA_STAGE2_FILESYSTEM_START,
              "Stage2 leaves no staging area before LittleFS");
static_assert(OTA_STAGE2_EEPROM_FLASH_OFFSET < OTA_STAGE2_RF_CAL_FLASH_OFFSET,
              "Stage2 EEPROM overlaps RF calibration");
static_assert(OTA_STAGE2_RF_CAL_FLASH_OFFSET < OTA_STAGE2_SDK_FLASH_OFFSET,
              "Stage2 RF calibration overlaps SDK data");

static uint32_t align_up(uint32_t value) {
  return (value + OTA_STAGE2_FLASH_SECTOR_SIZE - 1) & ~(OTA_STAGE2_FLASH_SECTOR_SIZE - 1);
}

static void start_download();
static void connect_timeout(void *);
static void stop_activity_led();

static void activity_led_tick(void *) {
  activity_led_on = !activity_led_on;
  digitalWrite(settings.activity_led_gpio,
               activity_led_on ? LOW : HIGH);
}

static void start_activity_led() {
  if (!activity_led_configured) return;
  activity_led_on = false;
  activity_led_tick(nullptr);
  os_timer_setfn(&activity_led_timer, activity_led_tick, nullptr);
  os_timer_arm(&activity_led_timer, 100, 1);
}

static void stop_activity_led() {
  if (!activity_led_configured) return;
  os_timer_disarm(&activity_led_timer);
  activity_led_on = false;
  digitalWrite(settings.activity_led_gpio, HIGH);
}

#ifndef SUPLA_STAGE2_RECOVERY
static void install_webgui_updater() {
  installing_webgui_updater = true;
  connection = &connections[1];
  tcp = &tcp_blocks[1];
  // Same builder host and port as the firmware download (from the contract).
  size_t used = 0;
  append_text(builder_path, sizeof(builder_path), &used, webgui_updater_path);
  header_used = 0;
  sector_used = 0;
  content_length = 0;
  received = 0;
  headers_done = false;
  tcp_connected = false;
  download_started = false;
  failed = false;
  Serial.println("Installing Stage2 WebGUI updater after OTA failure");
  wifi_station_connect();
  os_timer_setfn(&timeout_timer, connect_timeout, nullptr);
  os_timer_arm(&timeout_timer, OTA_STAGE2_CONNECT_TIMEOUT_MS, 0);
}
#endif

static void fail(const char *reason) {
  if (failed) return;
  failed = true;
  ++failure_count;
  os_timer_disarm(&timeout_timer);
  if (tcp_connected) espconn_disconnect(connection);
  Serial.print("Stage2 recovery stopped: ");
  Serial.println(reason);
  Serial.print("Stage2 failure count: ");
  Serial.println(failure_count);
#ifdef SUPLA_STAGE2_RECOVERY
  start_recovery(reason);
#else
  if (recovery_update_attempted && !installing_webgui_updater) {
    install_webgui_updater();
  } else {
    Serial.println("Stage2 WebGUI updater could not be installed.");
  }
#endif
}

static void connect_timeout(void *) {
  if (headers_done) {
    Serial.print("Stage2 download timeout: received "); Serial.print(received);
    Serial.print(" of "); Serial.println(content_length);
    fail("HTTP download timeout");
  } else if (tcp_connected || download_started) {
    fail("HTTP response timeout");
  } else {
    fail("WiFi connection timeout");
  }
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

// Never pass untrusted contract data straight to Print: an invalid record may
// not be NUL terminated and would otherwise read past its fixed-size field.
static void log_contract_text(const char *label, const char *value, uint32_t size) {
  uint32_t length;
  Serial.print(label);
  if (!exact_nul_terminated(value, size, &length)) {
    Serial.println("<unterminated>");
    return;
  }
  Serial.write(reinterpret_cast<const uint8_t *>(value), length);
  Serial.println();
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
  const uint32_t sketch_size = ESP.getSketchSize();
  if (!sketch_size) return false;
  stage_storage_start = align_up(sketch_size);
#ifndef SUPLA_STAGE2_RECOVERY
  // Stage2 must leave the staging area promised to the main firmware. The
  // WebGui image is larger by design and simply stages after itself.
  if (stage_storage_start > OTA_STAGE2_LOADER_IMAGE_END) return false;
#endif
  if (stage_storage_start >= OTA_STAGE2_FILESYSTEM_START) return false;
  Serial.print("Stage2 image end: 0x"); Serial.println(stage_storage_start, HEX);

  uint32_t flash_id = spi_flash_get_id();
  uint8_t capacity = static_cast<uint8_t>((flash_id >> 16) & 0xffU);
  Serial.print("Stage2 flash ID: 0x"); Serial.println(flash_id, HEX);
  if (capacity < 20 || capacity > 24) return false;
  uint32_t size = 1UL << capacity;
  Serial.print("Detected flash size: "); Serial.println(size);
  if (size > OTA_STAGE2_FLASH_SIZE_BYTES) {
    if (!flashchip) return false;
    Serial.print("Stage2 SDK flash limit: "); Serial.println(flashchip->chip_size);
    // The booted target deliberately declares a 1 MiB layout. Permit only
    // Stage2's raw staging operations to address the remaining physical chip.
    flashchip->chip_size = size;
    Serial.print("Stage2 SDK staging limit set to: "); Serial.println(flashchip->chip_size);
    // Keep the downloaded 1 MiB-layout firmware out of its own first MiB.
    // eboot copies from this physical-flash source to offset zero.
    stage_storage_end = size;
    Serial.print("Stage2 staging above 1 MiB; staging end: 0x");
    Serial.println(stage_storage_end, HEX);
  } else {
    Serial.println("Stage2 staging below LittleFS in 1 MiB recovery area");
  }
  return true;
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
  size_t used = 0;
  return append_text(builder_path, sizeof(builder_path), &used, path) &&
         append_text(builder_path, sizeof(builder_path), &used, separator) &&
         append_text(builder_path, sizeof(builder_path), &used, "firmware=") &&
         append_text(builder_path, sizeof(builder_path), &used, settings.options_hash) &&
         append_text(builder_path, sizeof(builder_path), &used, "&type=gz");
}

// Places an image of the given size at the end of the staging area.
static bool begin_staging(uint32_t length) {
  const uint32_t stage_floor = stage_storage_end > OTA_STAGE2_FLASH_SIZE_BYTES
                                   ? OTA_STAGE2_FLASH_SIZE_BYTES
                                   : stage_storage_start;
  const uint32_t max_image_size = stage_storage_end - stage_floor;
  if (length < OTA_STAGE2_MIN_IMAGE_SIZE || length > max_image_size) return false;
  content_length = length;
  Serial.print("Stage2 HTTP image size: "); Serial.println(content_length);
  stage_start = stage_storage_end - align_up(content_length);
  if (stage_start < stage_floor || stage_start + align_up(content_length) != stage_storage_end) return false;
  Serial.print("Stage2 staging start: 0x"); Serial.println(stage_start, HEX);
  write_address = stage_start;
  received = 0;
  sector_used = 0;
  return true;
}

static bool parse_headers() {
  header[header_used] = 0;
  if (header_used < 12 || memcmp(header, "HTTP/1.", 7) != 0) return false;
  Serial.print("Stage2 HTTP status: ");
  Serial.write(header + 9, 3);
  Serial.println();
  if (header[9] != '2' || header[10] != '0' || header[11] != '0') return false;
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
  return begin_staging(length);
}

static bool flush_sector(bool final) {
  if (!sector_used || (!final && sector_used != OTA_STAGE2_FLASH_SECTOR_SIZE)) return true;
  uint16_t write_size = sector_used;
  while (sector_used & 3) sector_buffer[sector_used++] = 0xff;
  if (final) {
    while (sector_used < OTA_STAGE2_FLASH_SECTOR_SIZE) sector_buffer[sector_used++] = 0xff;
    write_size = OTA_STAGE2_FLASH_SECTOR_SIZE;
  }
  SpiFlashOpResult erase_result = spi_flash_erase_sector(write_address / OTA_STAGE2_FLASH_SECTOR_SIZE);
  if (erase_result != SPI_FLASH_RESULT_OK) {
    Serial.print("Stage2 flash erase failed: result="); Serial.print(erase_result);
    Serial.print(" address=0x"); Serial.println(write_address, HEX);
    return false;
  }
  SpiFlashOpResult write_result = spi_flash_write(write_address, reinterpret_cast<uint32_t *>(sector_buffer), write_size);
  if (write_result != SPI_FLASH_RESULT_OK) {
    Serial.print("Stage2 flash write failed: result="); Serial.print(write_result);
    Serial.print(" address=0x"); Serial.println(write_address, HEX);
    return false;
  }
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
      if (flash_offset >= OTA_STAGE2_FILESYSTEM_START ||
          segment.size > OTA_STAGE2_FILESYSTEM_START - flash_offset) return false;
      has_irom = true;
    }
    else if (!((segment.address >= 0x3ffe8000UL && segment.address <= 0x3fffffffUL && segment.size <= 0x40000000UL - segment.address) ||
               (segment.address >= 0x40100000UL && segment.address < 0x40108000UL && segment.size <= 0x40108000UL - segment.address))) return false;
    position += segment.size;
  }
  return has_irom && position < content_length;
}

// eboot recognises gzip (1f 8b) in ACTION_COPY_RAW and unpacks while copying
// to 0x000000, so only the gzip header and the original size (ISIZE, last
// 4 bytes) can be checked before restart.
static bool validate_gzip_image(bool *is_gzip) {
  uint8_t head[4] __attribute__((aligned(4)));
  uint8_t tail[8] __attribute__((aligned(4)));
  *is_gzip = false;
  if (content_length < OTA_STAGE2_MIN_IMAGE_SIZE ||
      spi_flash_read(stage_start, reinterpret_cast<uint32_t *>(head), sizeof(head)) != SPI_FLASH_RESULT_OK) return false;
  if (head[0] != 0x1f || head[1] != 0x8b) return true;
  *is_gzip = true;
  if (head[2] != 8) return false;
  const uint32_t isize_address = stage_start + content_length - 4;
  const uint32_t read_address = isize_address & ~3UL;
  if (spi_flash_read(read_address, reinterpret_cast<uint32_t *>(tail), sizeof(tail)) != SPI_FLASH_RESULT_OK) return false;
  const uint8_t *isize = tail + (isize_address - read_address);
  const uint32_t image_size = isize[0] | (isize[1] << 8) | (static_cast<uint32_t>(isize[2]) << 16) |
                              (static_cast<uint32_t>(isize[3]) << 24);
  Serial.print("Stage2 gzip image size: "); Serial.println(image_size);
  // When staging below LittleFS the unpacked image is written over the start
  // of the staging area while it is still being read. The gap between bytes
  // written and bytes read only grows (up to deflate's small stored-block
  // overhead), so writing cannot overtake reading while the unpacked image
  // ends below the staging end; keep two sectors for alignment and overhead.
  uint32_t image_limit = OTA_STAGE2_FILESYSTEM_START;
  if (stage_storage_end <= OTA_STAGE2_FLASH_SIZE_BYTES) image_limit = stage_storage_end - 2 * OTA_STAGE2_FLASH_SECTOR_SIZE;
  return image_size >= OTA_STAGE2_MIN_IMAGE_SIZE && image_size <= image_limit;
}

// Validates the complete staged image and schedules the eboot copy; returns
// the failure reason or nullptr.
static const char *commit_image() {
  if (!flush_sector(true)) return "flash write failed";
  bool is_gzip;
  if (!validate_gzip_image(&is_gzip)) return "invalid gzip image";
  if (!is_gzip && !validate_image()) return "invalid ESP image";
  eboot_command command;
  memset(&command, 0, sizeof(command));
  command.action = ACTION_COPY_RAW;
  command.args[0] = stage_start;
  command.args[1] = 0;
  // eboot rounds raw copies up to a sector itself and reads ISIZE of a gzip
  // image from the last 4 bytes of this length, so pass the exact size.
  command.args[2] = content_length;
  Serial.println("Stage2 image validated; scheduling eboot copy to 0x000000");
  eboot_command_write(&command);
  return nullptr;
}

static void finish_if_complete() {
  if (received != content_length) return;
  const char *error = commit_image();
  if (error) { fail(error); return; }
  Serial.println("Stage2 update result: eboot copy command written; restarting");
  system_restart();
}

static void on_receive(void *, char *data, unsigned short length) {
  uint16_t offset = 0;
  if (failed) return;
  if (!headers_done) {
    while (offset < length && header_used < STAGE2_HTTP_HEADER_BUFFER_SIZE - 1) {
      header[header_used++] = static_cast<uint8_t>(data[offset++]);
      if (header_used >= 4 && memcmp(header + header_used - 4, "\r\n\r\n", 4) == 0) {
        headers_done = parse_headers();
        if (!headers_done) {
          fail("HTTP response rejected");
          return;
        }
        break;
      }
    }
  if (!headers_done) {
    if (header_used >= STAGE2_HTTP_HEADER_BUFFER_SIZE - 1) fail("HTTP headers exceed 2047 bytes");
    return;
  }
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
  size_t length = 0;
  if (!append_text(request, sizeof(request), &length, "GET ") ||
      !append_text(request, sizeof(request), &length, builder_path) ||
      !append_text(request, sizeof(request), &length, " HTTP/1.1\r\nHost: ") ||
      !append_text(request, sizeof(request), &length, builder_host) ||
      !append_text(request, sizeof(request), &length,
                   "\r\nUser-Agent: Supla-Stage2/1\r\nAccept: application/octet-stream\r\nConnection: close\r\n\r\n")) {
    fail("HTTP request invalid");
    return;
  }
  Serial.print("Stage2 HTTP URL: http://"); Serial.print(builder_host);
  if (builder_port != 80) { Serial.print(':'); Serial.print(builder_port); }
  Serial.println(builder_path);
  if (espconn_sent(connection, reinterpret_cast<uint8_t *>(request), length) != ESPCONN_OK) { fail("HTTP request failed"); return; }
  os_timer_disarm(&timeout_timer);
  os_timer_arm(&timeout_timer, OTA_STAGE2_RECEIVE_TIMEOUT_MS, 0);
}
static void on_dns(const char *, ip_addr_t *ip, void *) {
  if (!ip) { fail("DNS failed"); return; }
  Serial.print("Stage2 DNS resolved: ");
  Serial.print(ip->addr & 0xff); Serial.print('.'); Serial.print((ip->addr >> 8) & 0xff);
  Serial.print('.'); Serial.print((ip->addr >> 16) & 0xff); Serial.print('.'); Serial.println((ip->addr >> 24) & 0xff);
  tcp->remote_ip[0] = ip->addr & 0xff; tcp->remote_ip[1] = (ip->addr >> 8) & 0xff;
  tcp->remote_ip[2] = (ip->addr >> 16) & 0xff; tcp->remote_ip[3] = (ip->addr >> 24) & 0xff;
  tcp->remote_port = builder_port;
  if (espconn_connect(connection) != ESPCONN_OK) fail("TCP connection failed");
}
static void start_download() {
  Serial.println("Stage2 starting DNS/HTTP download");
  memset(connection, 0, sizeof(*connection)); memset(tcp, 0, sizeof(*tcp));
  connection->type = ESPCONN_TCP; connection->proto.tcp = tcp;
  // espconn rejects a local port that a stale connection still holds.
  tcp->local_port = espconn_port();
  espconn_regist_connectcb(connection, on_connect); espconn_regist_recvcb(connection, on_receive); espconn_regist_disconcb(connection, on_disconnect);
  err_t result = espconn_gethostbyname(connection, builder_host, &dns_address, on_dns);
  if (result == ESPCONN_OK) on_dns(nullptr, &dns_address, nullptr);
  else if (result != ESPCONN_INPROGRESS) fail("DNS start failed");
}

#ifdef SUPLA_STAGE2_RECOVERY
// Minimal HTTP server for the recovery AP on the raw lwIP TCP API (the espconn
// server never releases its connection slots with the Arduino core). GET
// returns the upload form; POST /update takes a multipart body with a single
// file field and streams the file through the same staging path as the Stage2
// download.
static struct tcp_pcb *http_pcb;
static os_timer_t http_timer;
static char http_boundary[72];
static const char *http_error;
static uint32_t http_body_left;
static uint16_t http_trailer_used;
static bool http_headers_done;
static bool http_preamble_done;
static bool http_responded;
static bool http_restart;

static const char http_page_begin[] PROGMEM =
    "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n"
    "<!doctype html><html><head><meta name=viewport content='width=device-width,initial-scale=1'>"
    "<title>Supla recovery</title></head><body><h3>Supla Stage2 recovery</h3><p>";
static const char http_page_end[] PROGMEM =
    "</p><form method=POST action=/update enctype='multipart/form-data'>"
    "<input type=file name=firmware accept='.bin,.gz' required>"
    "<button type=submit>Upload firmware</button></form></body></html>";
static const char http_uploaded[] PROGMEM =
    "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nFirmware uploaded. Rebooting...";
static const char http_failed[] PROGMEM =
    "HTTP/1.1 500 Internal Server Error\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nFirmware update failed: ";

static void http_restart_now(void *) { system_restart(); }

static err_t http_on_sent(void *, struct tcp_pcb *pcb, u16_t) {
  if (!http_restart || pcb != http_pcb) return ERR_OK;
  // The response is acknowledged: close so the browser finishes the request,
  // then restart into the eboot copy.
  http_pcb = nullptr;
  os_timer_disarm(&http_timer);
  os_timer_arm(&http_timer, 200, 0);
  tcp_arg(pcb, nullptr);
  tcp_recv(pcb, nullptr);
  tcp_err(pcb, nullptr);
  tcp_sent(pcb, nullptr);
  if (tcp_close(pcb) != ERR_OK) {
    tcp_abort(pcb);
    return ERR_ABRT;
  }
  return ERR_OK;
}

// The response is built in the sector buffer, which is idle once the request
// is answered; lwIP copies it and sends it before the FIN.
static void http_respond(const char *first, const char *text, const char *last) {
  char *out = reinterpret_cast<char *>(sector_buffer);
  strncpy_P(out, first, sizeof(sector_buffer) - 1);
  out[sizeof(sector_buffer) - 1] = '\0';
  size_t used = strlen(out);
  if (text) append_text(out, sizeof(sector_buffer), &used, text);
  if (last) {
    strncpy_P(out + used, last, sizeof(sector_buffer) - 1 - used);
    out[sizeof(sector_buffer) - 1] = '\0';
    used = strlen(out);
  }
  http_responded = true;
  sector_used = 0;
  if (used > tcp_sndbuf(http_pcb)) used = tcp_sndbuf(http_pcb);
  tcp_write(http_pcb, out, used, TCP_WRITE_FLAG_COPY);
  tcp_output(http_pcb);
  if (http_restart) {
    // Restart even if the browser never acknowledges the response.
    os_timer_arm(&http_timer, 2000, 0);
  }
}

static void http_fail(const char *reason) {
  Serial.print("Recovery upload failed: ");
  Serial.println(reason);
  if (http_headers_done && http_body_left) {
    // Answer once the browser has sent the whole body.
    if (!http_error) http_error = reason;
    return;
  }
  http_respond(http_failed, reason, nullptr);
}

static const char *http_header_value(const char *name) {
  const size_t length = strlen(name);
  for (const char *line = strstr(reinterpret_cast<const char *>(header), "\r\n"); line;
       line = strstr(line + 2, "\r\n")) {
    if (strncasecmp(line + 2, name, length) == 0) {
      const char *value = line + 2 + length;
      while (*value == ' ' || *value == '\t') ++value;
      return value;
    }
  }
  return nullptr;
}

static bool http_parse_upload_headers() {
  const char *length_value = http_header_value("Content-Length:");
  const char *type_value = http_header_value("Content-Type:");
  if (!length_value || !type_value) return false;
  char *end = nullptr;
  const unsigned long length = strtoul(length_value, &end, 10);
  if (end == length_value || (*end != '\r' && *end != ' ')) return false;
  const char *boundary = strstr(type_value, "boundary=");
  const char *line_end = strstr(type_value, "\r\n");
  if (!boundary || (line_end && boundary > line_end)) return false;
  boundary += 9;
  if (*boundary == '"') ++boundary;
  size_t used = 0;
  while (boundary[used] && boundary[used] != '"' && boundary[used] != ';' && boundary[used] != '\r' &&
         boundary[used] != ' ') {
    if (used + 1 >= sizeof(http_boundary)) return false;
    http_boundary[used] = boundary[used];
    ++used;
  }
  http_boundary[used] = '\0';
  http_body_left = length;
  return used > 0;
}

// Checks the multipart preamble "--<boundary>\r\n<part headers>\r\n\r\n" and
// stages the file, which is followed only by "\r\n--<boundary>--\r\n".
static bool http_begin_file() {
  const size_t boundary_length = strlen(http_boundary);
  const uint32_t trailer_length = boundary_length + 8;
  return header_used > boundary_length + 4 && header[0] == '-' && header[1] == '-' &&
         memcmp(header + 2, http_boundary, boundary_length) == 0 &&
         header[boundary_length + 2] == '\r' && header[boundary_length + 3] == '\n' &&
         http_body_left > trailer_length && begin_staging(http_body_left - trailer_length);
}

static bool http_accept_trailer(char value) {
  const size_t boundary_length = strlen(http_boundary);
  const uint16_t index = http_trailer_used++;
  if (index < 4) return value == "\r\n--"[index];
  if (index < boundary_length + 4) return value == http_boundary[index - 4];
  if (index < boundary_length + 8) return value == "--\r\n"[index - boundary_length - 4];
  return false;
}

static void http_process(const char *data, uint16_t length) {
  uint16_t offset = 0;
  if (http_responded) return;
  if (!http_headers_done) {
    while (offset < length && header_used < STAGE2_HTTP_HEADER_BUFFER_SIZE - 1) {
      header[header_used++] = static_cast<uint8_t>(data[offset++]);
      if (header_used >= 4 && memcmp(header + header_used - 4, "\r\n\r\n", 4) == 0) {
        http_headers_done = true;
        break;
      }
    }
    if (!http_headers_done) {
      if (header_used >= STAGE2_HTTP_HEADER_BUFFER_SIZE - 1) http_fail("request headers too long");
      return;
    }
    header[header_used] = 0;
    if (memcmp(header, "POST /update ", 13) != 0) {
      http_respond(http_page_begin, recovery_reason, http_page_end);
      return;
    }
    if (!http_parse_upload_headers()) {
      http_fail("invalid upload request");
      return;
    }
    header_used = 0;
  }
  while (offset < length && http_body_left) {
    if (http_error) {
      uint16_t skip = length - offset;
      if (skip > http_body_left) skip = http_body_left;
      offset += skip;
      http_body_left -= skip;
    } else if (!http_preamble_done) {
      header[header_used++] = static_cast<uint8_t>(data[offset++]);
      --http_body_left;
      if (header_used >= 4 && memcmp(header + header_used - 4, "\r\n\r\n", 4) == 0) {
        if (!http_begin_file()) http_fail("invalid or too large file");
        http_preamble_done = true;
      } else if (header_used >= STAGE2_HTTP_HEADER_BUFFER_SIZE - 1) {
        http_fail("multipart headers too long");
      }
    } else if (received < content_length) {
      uint32_t chunk = content_length - received;
      if (chunk > static_cast<uint32_t>(length - offset)) chunk = length - offset;
      if (!accept_body(reinterpret_cast<const uint8_t *>(data) + offset, chunk)) http_fail("flash write failed");
      offset += chunk;
      http_body_left -= chunk;
    } else {
      if (!http_accept_trailer(data[offset++])) http_fail("unexpected multipart data");
      --http_body_left;
    }
  }
  if (http_body_left || http_responded) return;
  if (http_error) {
    http_respond(http_failed, http_error, nullptr);
    return;
  }
  if (!http_preamble_done || received != content_length || http_trailer_used != strlen(http_boundary) + 8) {
    http_fail("incomplete upload");
    return;
  }
  const char *error = commit_image();
  if (error) {
    http_fail(error);
    return;
  }
  Serial.println("Recovery upload validated; restarting");
  http_restart = true;
  http_respond(http_uploaded, nullptr, nullptr);
}

static void http_on_error(void *arg, err_t) {
  if (arg == http_pcb) http_pcb = nullptr;
}

static err_t http_on_recv(void *, struct tcp_pcb *pcb, struct pbuf *p, err_t) {
  if (!p || pcb != http_pcb) {
    if (p) {
      tcp_recved(pcb, p->tot_len);
      pbuf_free(p);
    }
    if (pcb == http_pcb) http_pcb = nullptr;
    tcp_arg(pcb, nullptr);
    tcp_recv(pcb, nullptr);
    tcp_err(pcb, nullptr);
    tcp_sent(pcb, nullptr);
    if (tcp_close(pcb) != ERR_OK) {
      tcp_abort(pcb);
      return ERR_ABRT;
    }
    return ERR_OK;
  }
  for (struct pbuf *q = p; q; q = q->next) http_process(static_cast<const char *>(q->payload), q->len);
  tcp_recved(pcb, p->tot_len);
  pbuf_free(p);
  if (http_responded && !http_restart) {
    // Send the queued response, then FIN; the remote side closes last.
    tcp_recv(pcb, nullptr);
    if (tcp_close(pcb) != ERR_OK) {
      tcp_abort(pcb);
      http_pcb = nullptr;
      return ERR_ABRT;
    }
    http_pcb = nullptr;
  }
  return ERR_OK;
}

static err_t http_on_accept(void *, struct tcp_pcb *pcb, err_t err) {
  if (err != ERR_OK || !pcb) return ERR_VAL;
  // One request at a time: the newest connection takes over.
  if (http_pcb) {
    tcp_arg(http_pcb, nullptr);
    tcp_recv(http_pcb, nullptr);
    tcp_err(http_pcb, nullptr);
    tcp_sent(http_pcb, nullptr);
    tcp_abort(http_pcb);
  }
  http_pcb = pcb;
  header_used = 0;
  http_trailer_used = 0;
  http_body_left = 0;
  http_error = nullptr;
  http_headers_done = false;
  http_preamble_done = false;
  http_responded = false;
  tcp_arg(pcb, pcb);
  tcp_recv(pcb, http_on_recv);
  tcp_err(pcb, http_on_error);
  tcp_sent(pcb, http_on_sent);
  return ERR_OK;
}

static void start_recovery(const char *reason) {
  if (recovery_mode) return;
  recovery_mode = true;
  size_t used = 0;
  append_text(recovery_reason, sizeof(recovery_reason), &used, reason);
  // Stage uploads right after this image, whatever stopped the download.
  stage_storage_start = align_up(ESP.getSketchSize());
  uint8_t mac[6];
  wifi_get_macaddr(SOFTAP_IF, mac);
  static const char hex[] = "0123456789ABCDEF";
  const char suffix[] = {hex[mac[4] >> 4], hex[mac[4] & 15], hex[mac[5] >> 4], hex[mac[5] & 15], '\0'};
  struct softap_config config;
  memset(&config, 0, sizeof(config));
  used = 0;
  append_text(reinterpret_cast<char *>(config.ssid), sizeof(config.ssid), &used, "SUPLA-RECOVERY-");
  append_text(reinterpret_cast<char *>(config.ssid), sizeof(config.ssid), &used, suffix);
  config.ssid_len = used;
  config.channel = 1;
  config.authmode = AUTH_OPEN;
  config.max_connection = 4;
  config.beacon_interval = 100;
  wifi_set_opmode_current(SOFTAP_MODE);
  wifi_softap_set_config_current(&config);
  wifi_softap_dhcps_start();
  os_timer_setfn(&http_timer, http_restart_now, nullptr);
  struct tcp_pcb *listener = tcp_new();
  if (listener && tcp_bind(listener, IP_ADDR_ANY, 80) == ERR_OK) {
    listener = tcp_listen(listener);
    if (listener) tcp_accept(listener, http_on_accept);
  }
  Serial.print("Recovery AP started: ");
  Serial.println(reinterpret_cast<const char *>(config.ssid));
  Serial.println("Recovery page: http://192.168.4.1/");
}
#endif

void setup() {
  uint32_t length;
  // Arduino does not initialize UART for sketches. This must be the first
  // Stage2 action so a bad image/reset is distinguishable from later failures.
  Serial.begin(115200);
  Serial.println();
  Serial.println("Stage2 setup entered");
  Serial.println("Stage2 version: recovery-1m-arduino");
  Serial.print("Stage2 free heap: "); Serial.println(ESP.getFreeHeap());
  Serial.print("Stage2 free sketch space: "); Serial.println(ESP.getFreeSketchSpace());
  Serial.print("Stage2 contract flash offset: 0x"); Serial.println(OTA_STAGE2_SETTINGS_FLASH_OFFSET, HEX);
  Serial.println("Stage2 reading EEPROM contract");
  if (spi_flash_read(OTA_STAGE2_SETTINGS_FLASH_OFFSET, reinterpret_cast<uint32_t *>(&settings), sizeof(settings)) != SPI_FLASH_RESULT_OK) {
    fail("cannot read main OTA contract");
    return;
  }
  const bool magic_ok = settings.magic == OTA_STAGE2_MAGIC;
  const bool size_ok = settings.size == sizeof(OtaStage2Settings);
  const uint32_t calculated_crc = otaStage2Crc32(reinterpret_cast<const uint8_t *>(&settings), offsetof(OtaStage2Settings, crc32));
  const bool crc_ok = settings.crc32 == calculated_crc;
  Serial.print("Stage2 contract magic: 0x"); Serial.print(settings.magic, HEX); Serial.print(" ok="); Serial.println(magic_ok);
  Serial.print("Stage2 contract size: "); Serial.print(settings.size); Serial.print(" expected="); Serial.print(sizeof(OtaStage2Settings)); Serial.print(" ok="); Serial.println(size_ok);
  Serial.print("Stage2 contract CRC: 0x"); Serial.print(settings.crc32, HEX); Serial.print(" calculated=0x"); Serial.print(calculated_crc, HEX); Serial.print(" ok="); Serial.println(crc_ok);
  if (!magic_ok || !size_ok || !crc_ok) {
    fail("invalid main OTA contract: magic/size/CRC");
    return;
  }
  Serial.print("Stage2 SSID length: ");
  if (exact_nul_terminated(settings.ssid, sizeof(settings.ssid), &length)) Serial.println(length);
  else Serial.println("unterminated");
  log_contract_text("Stage2 options hash: ", settings.options_hash, sizeof(settings.options_hash));
  log_contract_text("Stage2 builder URL: ", settings.builder_url, sizeof(settings.builder_url));
  log_contract_text("Stage2 board ID: ", settings.board_id, sizeof(settings.board_id));
  log_contract_text("Stage2 profile ID: ", settings.profile_id, sizeof(settings.profile_id));
  Serial.print("Stage2 activity LED GPIO: "); Serial.println(settings.activity_led_gpio);
  Serial.print("Stage2 flags: 0x"); Serial.println(settings.flags, HEX);
  if (!otaStage2RequiredFieldsAreValid(&settings)) {
    fail("invalid main OTA contract: required fields");
    return;
  }
  Serial.println("Stage2 contract required fields: valid");
  pinMode(settings.activity_led_gpio, OUTPUT);
  activity_led_configured = true;
  start_activity_led();
  if (!(settings.flags & OTA_STAGE2_FLAG_RECOVERY_ONLY)) {
    fail("recovery-only flag is required to protect LittleFS");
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
      !length || !option_hash_is_valid() ||
      !parse_builder_url()) {
    fail("invalid required OTA fields");
    return;
  }
  Serial.println("Stage2 will preserve the 64 KiB LittleFS region.");
  if (!verify_flash_size()) {
    fail("unsupported flash size; expected 1 MiB");
    return;
  }
  wifi_station_set_auto_connect(0); wifi_set_opmode_current(STATION_MODE);
  struct station_config config; memset(&config, 0, sizeof(config));
  memcpy(config.ssid, settings.ssid, sizeof(settings.ssid)); memcpy(config.password, settings.password, sizeof(settings.password));
  wifi_station_set_config_current(&config);
  recovery_update_attempted = true;
  Serial.println("Stage2 WiFi connect requested");
  wifi_station_connect();
  os_timer_setfn(&timeout_timer, connect_timeout, nullptr);
  os_timer_arm(&timeout_timer, OTA_STAGE2_CONNECT_TIMEOUT_MS, 0);
}

void loop() {
#ifdef SUPLA_STAGE2_RECOVERY
  if (recovery_mode) return;
#endif
  const int8_t wifi_status = wifi_station_get_connect_status();
  if (wifi_status != last_wifi_status) {
    last_wifi_status = wifi_status;
    Serial.print("Stage2 WiFi status: "); Serial.println(wifi_status);
  }
  if (!failed && !download_started && wifi_status == STATION_GOT_IP) {
    Serial.println("Stage2 WiFi connected (got IP)");
    download_started = true;
    start_download();
  }
}
