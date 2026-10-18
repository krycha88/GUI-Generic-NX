// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#include "zigbee_tuya.h"

#ifdef SUPLA_ZIGBEE

#include <Zigbee.h>
#include <aps/esp_zigbee_aps.h>

namespace ZigbeeTuya {
bool begin(const uint8_t *data, uint16_t size, uint16_t *offset) {
  if (!data || !offset || size < 9 || (data[0] & 0x03) != 0x01)
    return false;
  const uint8_t headerSize = (data[0] & 0x04) ? 5 : 3;
  if (size < headerSize + 6 ||
      (data[headerSize - 1] != 0x01 && data[headerSize - 1] != 0x02))
    return false;
  *offset = headerSize + 2;
  return true;
}

bool next(const uint8_t *data, uint16_t size, uint16_t *offset,
          Report *report) {
  if (!data || !offset || !report) return false;
  while (*offset <= size && size - *offset >= 4) {
    const uint8_t dp = data[*offset];
    const uint8_t type = data[*offset + 1];
    const uint16_t length =
        (static_cast<uint16_t>(data[*offset + 2]) << 8) | data[*offset + 3];
    *offset += 4;
    if (length > size - *offset) {
      *offset = size;
      return false;
    }
    const uint8_t *value = data + *offset;
    *offset += length;
    if (!length || length > 4 ||
        (type != 0x02 && type != 0x01 && type != 0x04))
      continue;
    uint32_t raw = 0;
    for (uint8_t i = 0; i < length; ++i) raw = (raw << 8) | value[i];
    if (type == 0x02 && length < 4 && (value[0] & 0x80))
      raw |= 0xFFFFFFFFu << (length * 8);
    *report = {dp, type, static_cast<int32_t>(raw)};
    return true;
  }
  return false;
}

bool gatewayStatusRequested(const uint8_t *data, uint16_t size) {
  if (!data || size < 5 || (data[0] & 0x0B) != 0x09) return false;
  const uint8_t headerSize = (data[0] & 0x04) ? 5 : 3;
  return size >= headerSize + 2 && data[headerSize - 1] == 0x25 &&
         data[headerSize] == 0 && data[headerSize + 1] == 0;
}

bool sendQueryLocked(uint16_t shortAddress, uint8_t endpoint) {
  if (shortAddress == 0xFFFF || !endpoint) return false;
  uint8_t command[] = {0x01, 0x00, 0x03};
  esp_zb_apsde_data_req_t request = {};
  request.dst_addr_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT;
  request.dst_addr.addr_short = shortAddress;
  request.dst_endpoint = endpoint;
  request.src_endpoint = 1;
  request.profile_id = ESP_ZB_AF_HA_PROFILE_ID;
  request.cluster_id = kCluster;
  request.asdu = command;
  request.asdu_length = sizeof(command);
  request.tx_options = ESP_ZB_APSDE_TX_OPT_ACK_TX;
  return esp_zb_aps_data_request(&request) == ESP_OK;
}

bool sendGatewayStatusLocked(uint16_t shortAddress, uint8_t endpoint,
                             uint8_t sequence) {
  if (shortAddress == 0xFFFF || !endpoint) return false;
  uint8_t command[] = {0x01, sequence, 0x25, 0x01, 0x00, 0x01};
  esp_zb_apsde_data_req_t request = {};
  request.dst_addr_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT;
  request.dst_addr.addr_short = shortAddress;
  request.dst_endpoint = endpoint;
  request.src_endpoint = 1;
  request.profile_id = ESP_ZB_AF_HA_PROFILE_ID;
  request.cluster_id = kCluster;
  request.asdu = command;
  request.asdu_length = sizeof(command);
  request.tx_options = ESP_ZB_APSDE_TX_OPT_ACK_TX;
  return esp_zb_aps_data_request(&request) == ESP_OK;
}
}

#endif
