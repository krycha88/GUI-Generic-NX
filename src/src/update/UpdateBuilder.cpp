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
#include "UpdateBuilder.h"
#include <supla/log_wrapper.h>

#ifdef SUPLA_HTTP_UPDATE
#ifdef ARDUINO_ARCH_ESP8266
#include <ESP8266WiFi.h>
#include <ESP8266httpUpdate.h>
#else
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPUpdate.h>
#endif

UpdateBuilder::UpdateBuilder(const char* url) {
  char fullUrl[256];

  if (strchr(url, '?') == nullptr) {
    snprintf(fullUrl, sizeof(fullUrl), "%s?ver=%s", url, BUILD_VERSION);
  }
  else {
    snprintf(fullUrl, sizeof(fullUrl), "%s&ver=%s", url, BUILD_VERSION);
  }

  parseURL = new ParseURL(fullUrl);
}

int UpdateBuilder::check() {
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
  client.setTimeout(5000);  // timeout 5 sekund

  SUPLA_LOG_INFO("Connecting to %s:%u", parseURL->getHost(), parseURL->getPort());

  if (!client.connect(parseURL->getHost(), parseURL->getPort())) {
    SUPLA_LOG_ERROR("Connection failed");
    return BUILDER_UPDATE_FAILED;
  }

  client.printf("GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: ESPUpdater/1.0\r\nConnection: close\r\n\r\n", parseURL->getPath(), parseURL->getHost());

  // Odczyt nagłówków HTTP do końca
  char line[128];
  unsigned long startTime = millis();
  while (client.connected()) {
    if (millis() - startTime > 5000) {  // timeout nagłówków
      SUPLA_LOG_WARNING("Header read timeout");
      client.stop();
      return BUILDER_UPDATE_FAILED;
    }

    size_t len = client.readBytesUntil('\n', line, sizeof(line) - 1);
    if (len == 0)
      continue;
    line[len] = '\0';
    if (len > 0 && line[len - 1] == '\r')
      line[len - 1] = '\0';
    if (strlen(line) == 0) {  // koniec nagłówków
      SUPLA_LOG_DEBUG("UpdateBuilder - Headers received");
      break;
    }
  }

  // Odczyt treści odpowiedzi strumieniowo i sprawdzanie statusu
  const char* patterns[] = {"NONE", "WAIT", "READY", "UNKNOWN", "ERROR"};
  int result = BUILDER_UPDATE_FAILED;
  size_t patIdx[5] = {0};

  startTime = millis();
  while (client.connected() || client.available()) {
    if (millis() - startTime > 5000) {  // timeout odczytu
      SUPLA_LOG_WARNING("Body read timeout");
      client.stop();
      return BUILDER_UPDATE_FAILED;
    }

    if (client.available()) {
      char c = client.read();
      for (int i = 0; i < 5; i++) {
        if (c == patterns[i][patIdx[i]]) {
          patIdx[i]++;
          if (patterns[i][patIdx[i]] == '\0') {
            // dopasowano pełny wzorzec
            switch (i) {
              case 0:
                result = BUILDER_UPDATE_NO_UPDATES;
                break;
              case 1:
                result = BUILDER_UPDATE_WAIT;
                break;
              case 2:
                result = BUILDER_UPDATE_READY;
                break;
              case 3:
                result = BUILDER_UPDATE_FAILED;
                break;
              case 4:
                result = BUILDER_UPDATE_FAILED;
                break;
            }
            client.stop();
            SUPLA_LOG_INFO("Update status: %s", patterns[i]);
            return result;
          }
        }
        else {
          patIdx[i] = 0;  // reset jeśli znak nie pasuje
        }
      }
    }
  }

  client.stop();
  return result;
}
#endif  // SUPLA_HTTP_UPDATE
