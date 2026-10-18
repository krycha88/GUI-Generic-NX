// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stddef.h>
#include <stdint.h>

// This file is the only definition of the main-firmware <-> Stage2 protocol.
// Stage2 is intentionally a consumer of this record and must not add fields
// or reinterpret its layout.

#define OTA_STAGE2_MAGIC 0x53554F32UL  // "SUO2"
#define OTA_STAGE2_EEPROM_OFFSET 512U

#define OTA_STAGE2_FLAG_RECOVERY_ONLY 0x00000001UL


// ESP8285/ESP8266 1 MiB recovery layout. These values are part of the
// main-firmware contract; Stage2 only consumes them.
#define OTA_STAGE2_FLASH_SIZE_BYTES 0x00100000UL
#define OTA_STAGE2_APP_AREA_END 0x000EB000UL
#define OTA_STAGE2_FILESYSTEM_START 0x000EB000UL
#define OTA_STAGE2_FILESYSTEM_END 0x000FB000UL
#define OTA_STAGE2_EEPROM_FLASH_OFFSET 0x000FB000UL
#define OTA_STAGE2_RF_CAL_FLASH_OFFSET 0x000FC000UL
#define OTA_STAGE2_SDK_FLASH_OFFSET 0x000FD000UL
#define OTA_STAGE2_LOADER_IMAGE_END 0x0003C000UL
#define OTA_STAGE2_FLASH_SECTOR_SIZE 4096UL
#define OTA_STAGE2_IMAGE_HEADER_OFFSET 0x00001000UL
#define OTA_STAGE2_MIN_IMAGE_SIZE 0x00002000UL
#define OTA_STAGE2_HTTP_HEADER_LIMIT 512U
#define OTA_STAGE2_CONNECT_TIMEOUT_MS 30000UL
#define OTA_STAGE2_RECEIVE_TIMEOUT_MS 120000UL
#define OTA_STAGE2_SETTINGS_FLASH_OFFSET \
  (OTA_STAGE2_EEPROM_FLASH_OFFSET + OTA_STAGE2_EEPROM_OFFSET)
#define OTA_STAGE2_TARGET_BOARD_ID "esp8285"
#define OTA_STAGE2_TARGET_PROFILE_ID "esp8285_1m"

#define OTA_STAGE2_SSID_SIZE 32U
#define OTA_STAGE2_PASSWORD_SIZE 64U
#define OTA_STAGE2_OPTIONS_HASH_SIZE 33U
#define OTA_STAGE2_BUILDER_URL_SIZE 96U
#define OTA_STAGE2_BOARD_ID_SIZE 16U
#define OTA_STAGE2_PROFILE_ID_SIZE 33U

#if defined(__GNUC__)
#define OTA_STAGE2_PACKED __attribute__((packed))
#else
#define OTA_STAGE2_PACKED
#endif

typedef struct OTA_STAGE2_PACKED {
  uint32_t magic;
  uint16_t size;
  uint32_t flags;
  char ssid[OTA_STAGE2_SSID_SIZE];
  char password[OTA_STAGE2_PASSWORD_SIZE];
  char options_hash[OTA_STAGE2_OPTIONS_HASH_SIZE];
  char builder_url[OTA_STAGE2_BUILDER_URL_SIZE];
  char board_id[OTA_STAGE2_BOARD_ID_SIZE];
  char profile_id[OTA_STAGE2_PROFILE_ID_SIZE];
  uint8_t activity_led_gpio;
  uint32_t crc32;
} OtaStage2Settings;

#ifdef __cplusplus
static_assert(sizeof(OtaStage2Settings) == 289, "Unexpected OTA Stage2 contract size");
static_assert(offsetof(OtaStage2Settings, crc32) == 285,
              "OTA Stage2 CRC must remain the final field");
#endif

static inline uint32_t otaStage2Crc32(const uint8_t *data, size_t size) {
  uint32_t crc = 0xFFFFFFFFUL;
  for (size_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320UL : 0U);
    }
  }
  return ~crc;
}

static inline void otaStage2Finalize(OtaStage2Settings *settings) {
  settings->magic = OTA_STAGE2_MAGIC;
  settings->size = sizeof(OtaStage2Settings);
  settings->crc32 = otaStage2Crc32((const uint8_t *)settings,
                                    offsetof(OtaStage2Settings, crc32));
}

static inline int otaStage2IsValid(const OtaStage2Settings *settings) {
  return settings != 0 && settings->magic == OTA_STAGE2_MAGIC &&
         settings->size == sizeof(OtaStage2Settings) &&
         settings->crc32 == otaStage2Crc32((const uint8_t *)settings,
                                             offsetof(OtaStage2Settings, crc32));
}

static inline int otaStage2FieldIsTerminated(const char *field, size_t size) {
  if (!field || !size) return 0;
  for (size_t i = 0; i < size; ++i) {
    if (field[i] == '\0') return 1;
  }
  return 0;
}

static inline int otaStage2FieldIsNonEmpty(const char *field, size_t size) {
  return otaStage2FieldIsTerminated(field, size) && field[0] != '\0';
}

static inline int otaStage2RequiredFieldsAreValid(const OtaStage2Settings *settings) {
  return otaStage2IsValid(settings) &&
         otaStage2FieldIsNonEmpty(settings->ssid, sizeof(settings->ssid)) &&
         otaStage2FieldIsTerminated(settings->password, sizeof(settings->password)) &&
         otaStage2FieldIsNonEmpty(settings->options_hash, sizeof(settings->options_hash)) &&
         otaStage2FieldIsNonEmpty(settings->builder_url, sizeof(settings->builder_url)) &&
         otaStage2FieldIsNonEmpty(settings->board_id, sizeof(settings->board_id)) &&
         otaStage2FieldIsNonEmpty(settings->profile_id, sizeof(settings->profile_id)) &&
         settings->activity_led_gpio <= 16U;
}
