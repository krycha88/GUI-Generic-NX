// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "backup_restore.h"
#include "../language/language.h"
#include "../sensor/distance_sensor_parameter.h"
#if defined(SUPLA_DISTANCE_SENSOR) || defined(SUPLA_DIRECT_LINKS)
#define SUPLA_BACKUP_GPM_CONFIG
#include <supla/sensor/general_purpose_measurement.h>
#endif

#ifdef SUPLA_BACKUP

#ifdef SUPLA_RELAY
#include "../device/light_relay.h"
#endif
#include "../html/web_message.h"
#include "../network/flash_web.h"
#include "../io_expander/io_expander.h"
#if defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32)
#include "../lua/lua_device.h"
#endif

#include <LittleFS.h>
#include <SuplaDevice.h>
#include <supla/storage/key_value.h>
#include <supla/storage/storage.h>

namespace Supla {
namespace Html {
namespace {

constexpr char kConfigFile[] = "/supla-dev.cfg";
constexpr char kBackupConfigFile[] = "/supla-dev.cfg.bak";
#ifdef SUPLA_RGBW
constexpr char kLightingConfigFile[] = "/supla/lightPwm";
#endif
#ifdef SUPLA_RF433
constexpr char kRfConfigFile[] = "/supla/rf433";
#endif
constexpr char kIncomingArchive[] = "/.backup-upload.tar";
constexpr size_t kBlockSize = 512;
constexpr size_t kMaxArchiveSize = 65535;

struct TarHeader {
  char name[100];
  char mode[8];
  char uid[8];
  char gid[8];
  char size[12];
  char mtime[12];
  char checksum[8];
  char type;
  char link[100];
  char magic[6];
  char version[2];
  char user[32];
  char group[32];
  char major[8];
  char minor[8];
  char prefix[155];
  char padding[12];
};

static_assert(sizeof(TarHeader) == kBlockSize, "Invalid tar header size");

bool hasArchiveExtension(const char *fileName) {
  if (!fileName)
    return false;
  const char *extension = strrchr(fileName, '.');
  return extension && strcmp(extension, ".tar") == 0;
}

bool isSafePath(const char *path) {
  return path && path[0] == '/' && !strstr(path, "..") && strlen(path) < 102;
}

void writeOctal(char *target, size_t targetSize, size_t value) {
  snprintf(target, targetSize, "%0*lo", static_cast<int>(targetSize - 1),
           static_cast<unsigned long>(value));
}

uint32_t checksum(const TarHeader &header) {
  const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&header);
  uint32_t sum = 0;
  for (size_t index = 0; index < sizeof(header); ++index)
    sum += index >= offsetof(TarHeader, checksum) &&
                   index < offsetof(TarHeader, checksum) + sizeof(header.checksum)
               ? ' '
               : bytes[index];
  return sum;
}

template <typename Server>
bool sendArchiveFile(Server *server, const char *path) {
  char absolutePath[102] = {};
  if (!path)
    return false;
  if (path[0] != '/') {
    snprintf(absolutePath, sizeof(absolutePath), "/%s", path);
    path = absolutePath;
  }
  File source = LittleFS.open(path, "r");
  if (!source || source.isDirectory())
    return false;
  TarHeader header = {};
  snprintf(header.name, sizeof(header.name), "%s", path + 1);
  memcpy(header.mode, "0000600", 7);
  writeOctal(header.size, sizeof(header.size), source.size());
  header.type = '0';
  memcpy(header.magic, "ustar", 5);
  memcpy(header.version, "00", 2);
  memset(header.checksum, ' ', sizeof(header.checksum));
  writeOctal(header.checksum, sizeof(header.checksum), checksum(header));
  server->sendContent(reinterpret_cast<const char *>(&header), sizeof(header));
  uint8_t buffer[kBlockSize];
  while (source.available()) {
    const size_t count = source.read(buffer, sizeof(buffer));
    if (!count) {
      source.close();
      return false;
    }
    server->sendContent(reinterpret_cast<const char *>(buffer), count);
  }
  const size_t padding = (kBlockSize - source.size() % kBlockSize) % kBlockSize;
  if (padding) {
    uint8_t zeros[kBlockSize] = {};
    server->sendContent(reinterpret_cast<const char *>(zeros), padding);
  }
  source.close();
  return true;
}

template <typename Server>
bool sendExistingArchiveFile(Server *server, const char *path) {
  return !LittleFS.exists(path) || sendArchiveFile(server, path);
}

#ifdef SUPLA_BACKUP_GPM_CONFIG
template <typename Server>
bool sendGpmConfig(Server *server, uint8_t channel) {
  if (channel == 0xFF) return true;
  constexpr size_t prefixSize = sizeof("/supla/") - 1;
  char path[prefixSize + SUPLA_CONFIG_MAX_KEY_SIZE] = "/supla/";
  Supla::Config::generateKey(path + prefixSize, channel, "gpm_common");
  return sendExistingArchiveFile(server, path);
}
#endif

size_t readOctal(const char *value, size_t length, bool *valid) {
  size_t result = 0;
  *valid = true;
  for (size_t index = 0; index < length && value[index]; ++index) {
    if (value[index] == ' ')
      continue;
    if (value[index] < '0' || value[index] > '7') {
      *valid = false;
      return 0;
    }
    result = (result << 3) + value[index] - '0';
  }
  return result;
}

enum class TarEntry { End, Entry, Invalid };

size_t tarPadding(size_t size) {
  return (kBlockSize - size % kBlockSize) % kBlockSize;
}

TarEntry readTarEntry(File &archive, char *target, size_t targetSize, size_t *size) {
  TarHeader header = {};
  if (archive.read(reinterpret_cast<uint8_t *>(&header), sizeof(header)) != sizeof(header))
    return TarEntry::Invalid;
  if (!header.name[0])
    return TarEntry::End;
  header.name[sizeof(header.name) - 1] = '\0';
  bool sizeValid = false;
  bool checksumValid = false;
  *size = readOctal(header.size, sizeof(header.size), &sizeValid);
  const size_t headerChecksum = readOctal(header.checksum, sizeof(header.checksum), &checksumValid);
  snprintf(target, targetSize, "/%s", header.name);
  if (!sizeValid || !checksumValid || checksum(header) != headerChecksum || header.type != '0' ||
      !isSafePath(target) || *size > kMaxArchiveSize)
    return TarEntry::Invalid;
  return TarEntry::Entry;
}

bool validateArchive(File &archive) {
  bool primarySeen = false;
  char target[sizeof(TarHeader::name) + 2] = {};
  size_t size = 0;
  TarEntry entry;
  while ((entry = readTarEntry(archive, target, sizeof(target), &size)) == TarEntry::Entry) {
    primarySeen = primarySeen || strcmp(target, kConfigFile) == 0;
    const size_t next = archive.position() + size + tarPadding(size);
    if (next > archive.size() || !archive.seek(next, SeekSet))
      return false;
  }
  return entry == TarEntry::End && primarySeen;
}

}  // namespace

BackupRestore::BackupRestore(Supla::EspWebServerAuth *webServer)
    : server(webServer) {
  if (!server)
    return;
  auto *nativeServer = server->getServerPtr();
  nativeServer->on("/backup/download", HTTP_GET, [this]() { download(); });
  nativeServer->on("/backup/restore", HTTP_POST,
      [this]() {
        // A successful restore schedules a restart, so checkAuth() no longer
        // sees config mode; reuse the result checked at upload start.
        const bool authorized = uploadAuthorized || server->checkAuth();
        uploadAuthorized = false;
        if (!authorized)
          return;
        auto *nativeServer = server->getServerPtr();
        nativeServer->sendHeader("Location", "/tools", true);
        nativeServer->send(303, "text/plain", "");
      }, [this]() { upload(); });
}

void BackupRestore::sendSection(Supla::WebSender *sender) {
  auto box = sender->tag("div");
  box.attr("class", "box").body([&]() {
    sender->tag("h3").body(flashText(sender, PSTR(S_BACKUP_RESTORE)));
    sender->tag("p").body(flashText(sender, PSTR(S_BACKUP_HINT)));
    auto download = sender->tag("form");
    download.attr("method", "GET").attr("action", "/backup/download").body([&]() {
      sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_BACKUP_DOWNLOAD)));
    });
    auto form = sender->tag("form");
    form.attr("method", "POST").attr("action", "/backup/restore")
        .attr("enctype", "multipart/form-data").attr("style", "margin-top: 12px").body([&]() {
          sender->voidTag("input").attr("type", "file").attr("name", "backup")
              .attr("accept", ".tar").attrIf("required", true);
          sender->tag("button").attr("type", "submit").body(flashText(sender, PSTR(S_RESTORE)));
        });
  });
}

bool BackupRestore::restoreArchive(const char *path) {
  File archive = LittleFS.open(path, "r");
  if (!archive)
    return false;
  if (!validateArchive(archive) || !archive.seek(0, SeekSet)) {
    archive.close();
    return false;
  }
#if defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32)
  NxLua::stop();
#endif
  bool result = true;
#ifdef SUPLA_RGBW
  bool lightingFileSeen = false;
#endif
#ifdef SUPLA_RF433
  bool rfFileSeen = false;
#endif
  char target[sizeof(TarHeader::name) + 2] = {};
  size_t size = 0;
  TarEntry entry;
  while (result && (entry = readTarEntry(archive, target, sizeof(target), &size)) != TarEntry::End) {
    if (entry == TarEntry::Invalid) {
      result = false;
      break;
    }
#ifdef SUPLA_RGBW
    lightingFileSeen |= strcmp(target, kLightingConfigFile) == 0;
#endif
#ifdef SUPLA_RF433
    rfFileSeen |= strcmp(target, kRfConfigFile) == 0;
#endif
    char *separator = strrchr(target, '/');
    if (separator && separator != target) {
      *separator = '\0';
      LittleFS.mkdir(target);
      *separator = '/';
    }
    File output = LittleFS.open(target, "w");
    if (!output) {
      result = false;
      break;
    }
    uint8_t buffer[kBlockSize];
    size_t left = size;
    while (left && result) {
      const size_t count = left > sizeof(buffer) ? sizeof(buffer) : left;
      result = static_cast<size_t>(archive.read(buffer, count)) == count &&
               output.write(buffer, count) == count;
      left -= count;
    }
    output.close();
    result = result && archive.seek(archive.position() + tarPadding(size), SeekSet);
  }
  archive.close();
#ifdef SUPLA_RGBW
  if (result && !lightingFileSeen && LittleFS.exists(kLightingConfigFile))
    result = LittleFS.remove(kLightingConfigFile);
#endif
#ifdef SUPLA_RF433
  if (result && !rfFileSeen && LittleFS.exists(kRfConfigFile))
    result = LittleFS.remove(kRfConfigFile);
#endif
  return result;
}

void BackupRestore::download() {
  if (!server || !server->checkAuth())
    return;
  auto *nativeServer = server->getServerPtr();
  if (!LittleFS.begin()) {
    WebMessage::error(PSTR(S_BACKUP_MOUNT_FAILED));
  } else {
    if (!LittleFS.exists(kConfigFile)) {
      WebMessage::error(PSTR(S_BACKUP_OPEN_FAILED));
    } else {
      nativeServer->sendHeader("Content-Disposition", "attachment; filename=GUI-Generic-NX-backup.tar");
      nativeServer->setContentLength(CONTENT_LENGTH_UNKNOWN);
      nativeServer->send(200, "application/x-tar", "");
      bool result = sendExistingArchiveFile(nativeServer, "/custom_ca.pem") &&
                    sendExistingArchiveFile(nativeServer, "/mqtt_ca.pem") &&
                    sendArchiveFile(nativeServer, kConfigFile) &&
                    sendExistingArchiveFile(nativeServer, kBackupConfigFile) &&
                    sendExistingArchiveFile(nativeServer, "/supla/cfg") &&
                    sendExistingArchiveFile(nativeServer, "/supla/ladderConfig") &&
#ifdef SUPLA_VIRTUAL_RELAY
                    sendExistingArchiveFile(nativeServer, "/supla/vRelay2") &&
#endif
#ifdef SUPLA_RF433
                    sendExistingArchiveFile(nativeServer, kRfConfigFile) &&
#endif
                    sendExistingArchiveFile(nativeServer, "/supla/adcCfg1") &&
                    sendExistingArchiveFile(nativeServer, "/supla/oledConfig") &&
                    sendExistingArchiveFile(nativeServer, "/supla/tftConfig") &&
                    sendExistingArchiveFile(nativeServer, "/supla/calcSens1") &&
                    sendExistingArchiveFile(nativeServer, "/supla/ioExpanders") &&
#ifdef SUPLA_RGBW
                    sendExistingArchiveFile(nativeServer, kLightingConfigFile) &&
#endif
                    sendExistingArchiveFile(nativeServer, "/supla/zigbee") &&
#ifdef SUPLA_ZIGBEE
                    sendExistingArchiveFile(nativeServer, "/supla/zbPortable") &&
#endif
#if defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32)
                    sendExistingArchiveFile(nativeServer, NxLua::SourcePath) &&
                    sendExistingArchiveFile(nativeServer, NxLua::PreviousPath) &&
#endif
#ifdef SUPLA_SUPLAN_ENABLED
                    sendExistingArchiveFile(nativeServer, "/supla/sl") &&
#endif
                    sendExistingArchiveFile(nativeServer, "/supla/outProtect") &&
                    sendExistingArchiveFile(nativeServer, "/supla/outConds");
      for (uint8_t slot = 0; result && slot < 6; ++slot) {
        char path[16] = {};
        snprintf(path, sizeof(path), "/supla/dl%u_v1", slot);
        result = sendExistingArchiveFile(nativeServer, path);
#ifdef SUPLA_DIRECT_LINKS
        if (result) result = sendGpmConfig(nativeServer, 122 + slot);
#endif
      }
#ifdef SUPLA_ULTRASONIC
      if (result && Ultrasonic::isConfigured()) {
        if (auto *sensor = Ultrasonic::measurement())
          result = sendGpmConfig(nativeServer, sensor->getChannelNumber());
      }
#endif
#ifdef SUPLA_VL53L0X
      if (result) {
        if (auto *sensor = Vl53l0x::measurement())
          result = sendGpmConfig(nativeServer, sensor->getChannelNumber());
      }
#endif
      uint8_t zeros[kBlockSize] = {};
      if (result) {
        nativeServer->sendContent(reinterpret_cast<const char *>(zeros), sizeof(zeros));
        nativeServer->sendContent(reinterpret_cast<const char *>(zeros), sizeof(zeros));
      }
      LittleFS.end();
      return;
    }
    LittleFS.end();
  }
  nativeServer->sendHeader("Location", "/tools", true);
  nativeServer->send(303, "text/plain", "");
}

void BackupRestore::upload() {
  if (!server)
    return;
  auto *nativeServer = server->getServerPtr();
  HTTPUpload &input = nativeServer->upload();
  switch (input.status) {
    case UPLOAD_FILE_START: {
      uploadAuthorized = server->checkAuth();
      uploadStarted = false;
      uploadFailed = !uploadAuthorized || !hasArchiveExtension(input.filename.c_str());
#ifdef SUPLA_IO_EXPANDER
      if (Supla::IoExpander::isJsonRestartPending()) {
        WebMessage::error(PSTR(S_RESTART_PENDING));
        uploadFailed = true;
      }
#endif
      if (uploadFailed || !LittleFS.begin()) {
        uploadFailed = true;
        break;
      }
      LittleFS.remove(kIncomingArchive);
      File file = LittleFS.open(kIncomingArchive, "w");
      uploadStarted = static_cast<bool>(file);
      uploadFailed = !uploadStarted;
      file.close();
      LittleFS.end();
      break;
    }
    case UPLOAD_FILE_WRITE: {
      if (!uploadAuthorized || !uploadStarted || uploadFailed || !LittleFS.begin()) {
        uploadFailed = true;
        break;
      }
      File file = LittleFS.open(kIncomingArchive, "a");
      if (!file || file.size() + input.currentSize > kMaxArchiveSize ||
          file.write(input.buf, input.currentSize) != input.currentSize) {
        uploadFailed = true;
      }
      file.close();
      LittleFS.end();
      break;
    }
    case UPLOAD_FILE_END: {
      bool restored = false;
      if (uploadAuthorized && uploadStarted && !uploadFailed && LittleFS.begin()) {
        File inputFile = LittleFS.open(kIncomingArchive, "r");
        const size_t size = inputFile ? inputFile.size() : 0;
        inputFile.close();
        if (size && size <= kMaxArchiveSize)
          restored = restoreArchive(kIncomingArchive);
        LittleFS.remove(kIncomingArchive);
        LittleFS.end();
      }
      if (restored) {
        auto *cfg = Supla::Storage::ConfigInstance();
        if (cfg) {
          static_cast<Supla::KeyValue *>(cfg)->removeAllMemory();
          restored = cfg->init();
        } else {
          restored = false;
        }
      }
      if (restored) {
#ifdef SUPLA_RELAY
        NxLightRelay::restorePending() = true;
#endif
        WebMessage::success(PSTR(S_RESTORED), true, "/tools");
        SuplaDevice.scheduleSoftRestart(5000);
      } else {
        WebMessage::error(PSTR(S_RESTORE_FAILED));
      }
      uploadStarted = false;
      break;
    }
    case UPLOAD_FILE_ABORTED:
      uploadStarted = false;
      uploadFailed = true;
      break;
    default:
      break;
  }
}

}  // namespace Html
}  // namespace Supla

#endif  // SUPLA_BACKUP
