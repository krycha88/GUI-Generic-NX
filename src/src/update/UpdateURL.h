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
#ifndef _UPDATE_URL_H
#define _UPDATE_URL_H

#include <Arduino.h>

#if defined(SUPLA_HTTP_UPDATE) && defined(ARDUINO_ARCH_ESP8266)
#include <ESP8266httpUpdate.h>
#elif defined(SUPLA_HTTP_UPDATE) && defined(ARDUINO_ARCH_ESP32)
#include <WiFi.h>
#include <WiFiClient.h>
#include <HTTPUpdate.h>
#endif

#include "ParseURL.h"

class UpdateURL {
 public:
  UpdateURL(const char* url);

  ~UpdateURL() { delete parseURL; }
  UpdateURL(const UpdateURL&) = delete;
  UpdateURL& operator=(const UpdateURL&) = delete;

  int update();

 private:
  ParseURL* parseURL;
};
#endif
