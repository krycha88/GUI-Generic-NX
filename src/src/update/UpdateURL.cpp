// SPDX-FileCopyrightText: krycha88
// SPDX-License-Identifier: GPL-2.0-or-later

/*
  Copyright (C) krycha88

  This program is free software; you can redistribute it and/or
  modify it under the terms of the GNU General Public License
  as published by the Free Software Foundation; either version 2
  of the License, or (at your option) any later version.
  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.
  You should have received a copy of the GNU General Public License
  along with this program; if not, write to the Free Software
  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/

#include "UpdateURL.h"
#include <supla/log_wrapper.h>
#ifdef ARDUINO_ARCH_ESP32
#include <WiFiClientSecure.h>
#endif

#ifdef SUPLA_HTTP_UPDATE
UpdateURL::UpdateURL(const char* url) {
  SUPLA_LOG_DEBUG("===== OTA URL =====\n%s\n===================", url);

  parseURL = new ParseURL(url);
}

int UpdateURL::update() {
  const char* host = parseURL->getHost();
  uint16_t port = parseURL->getPort();
  const char* path = parseURL->getPath();

  SUPLA_LOG_DEBUG("===== OTA DEBUG =====\nHost: %s\nPort: %u\nPath: %s\n=====================", host, port, path);

  if (host[0] == '\0' || port == 0) {
    SUPLA_LOG_ERROR("Invalid URL");
    return HTTP_UPDATE_FAILED;
  }
#ifdef ARDUINO_ARCH_ESP32
  WiFiClient plainClient;
  WiFiClientSecure secureClient;
  const bool https = strcmp(parseURL->getProtocol(), "https") == 0;
  if (https)
    secureClient.setInsecure();
  WiFiClient &client = https ? secureClient : plainClient;
#else
  WiFiClient client;
#endif

  SUPLA_LOG_INFO("Connecting to %s:%u", host, port);

  if (!client.connect(host, port)) {
    SUPLA_LOG_ERROR("Connection failed");
    return HTTP_UPDATE_FAILED;
  }

  SUPLA_LOG_INFO("Connected OK");

  SUPLA_LOG_INFO("Starting OTA from: %s", path);

#ifdef ARDUINO_ARCH_ESP8266

  ESPhttpUpdate.rebootOnUpdate(false);
  ESPhttpUpdate.closeConnectionsOnUpdate(false);

  SUPLA_LOG_INFO("ESP8266 OTA start...");

  auto ret = ESPhttpUpdate.update(client, host, port, path);

#elif ARDUINO_ARCH_ESP32

  httpUpdate.rebootOnUpdate(false);

  SUPLA_LOG_INFO("ESP32 OTA start...");

  auto ret = httpUpdate.update(client, host, port, path);

#endif

  SUPLA_LOG_INFO("===== OTA RESULT =====");

  switch (ret) {
    case HTTP_UPDATE_FAILED:
#ifdef ARDUINO_ARCH_ESP8266
      SUPLA_LOG_ERROR("Update failed Error (%d): %s", ESPhttpUpdate.getLastError(), ESPhttpUpdate.getLastErrorString().c_str());
#else
      SUPLA_LOG_ERROR("Update failed Error (%d): %s", httpUpdate.getLastError(), httpUpdate.getLastErrorString().c_str());
#endif
      break;

    case HTTP_UPDATE_NO_UPDATES:
      SUPLA_LOG_INFO("No updates available");
      break;

    case HTTP_UPDATE_OK:
      SUPLA_LOG_INFO("Update OK");
      break;
  }

  SUPLA_LOG_INFO("======================");

  client.stop();

  return ret;
}
#endif  // SUPLA_HTTP_UPDATE
