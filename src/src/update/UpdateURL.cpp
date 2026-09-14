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

#ifdef SUPLA_HTTP_UPDATE
UpdateURL::UpdateURL(const char* url) {
  Serial.println();
  Serial.println("===== OTA URL =====");
  Serial.println(url);
  Serial.println("===================");

  parseURL = new ParseURL(url);
}

int UpdateURL::update() {
  const char* host = parseURL->getHost();
  uint16_t port = parseURL->getPort();
  const char* path = parseURL->getPath();

  Serial.println();
  Serial.println("===== OTA DEBUG =====");
  Serial.print("Host: ");
  Serial.println(host);

  Serial.print("Port: ");
  Serial.println(port);

  Serial.print("Path: ");
  Serial.println(path);
  Serial.println("=====================");

  if (host[0] == '\0' || port == 0) {
    Serial.println("ERROR: Invalid URL");
    return HTTP_UPDATE_FAILED;
  }
  WiFiClient client;

  Serial.print("Connecting to ");
  Serial.print(host);
  Serial.print(":");
  Serial.println(port);

  if (!client.connect(host, port)) {
    Serial.println("Connection failed");
    return HTTP_UPDATE_FAILED;
  }

  Serial.println("Connected OK");

  Serial.print("Starting OTA from: ");
  Serial.println(path);

#ifdef ARDUINO_ARCH_ESP8266

  ESPhttpUpdate.rebootOnUpdate(false);
  ESPhttpUpdate.closeConnectionsOnUpdate(false);

  Serial.println("ESP8266 OTA start...");

  auto ret = ESPhttpUpdate.update(client, host, port, path);

#elif ARDUINO_ARCH_ESP32

  httpUpdate.rebootOnUpdate(false);

  Serial.println("ESP32 OTA start...");

  auto ret = httpUpdate.update(client, host, port, path);

#endif

  Serial.println();
  Serial.println("===== OTA RESULT =====");

  switch (ret) {
    case HTTP_UPDATE_FAILED:
#ifdef ARDUINO_ARCH_ESP8266
      Serial.printf("Update failed Error (%d): %s\n", ESPhttpUpdate.getLastError(), ESPhttpUpdate.getLastErrorString().c_str());
#else
      Serial.printf("Update failed Error (%d): %s\n", httpUpdate.getLastError(), httpUpdate.getLastErrorString().c_str());
#endif
      break;

    case HTTP_UPDATE_NO_UPDATES:
      Serial.println("No updates available");
      break;

    case HTTP_UPDATE_OK:
      Serial.println("Update OK");
      break;
  }

  Serial.println("======================");

  client.stop();

  return ret;
}
#endif  // SUPLA_HTTP_UPDATE
