// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef ARDUINO_ARCH_ESP32
#include "../network/secure_client.h"

class UpdateClient {
 public:
  NetworkClient &forProtocol(const char *protocol) {
    if (strcmp(protocol, "https") != 0) return plain;
    secure.setInsecure();
    return secure;
  }

 private:
  NetworkClient plain;
#ifdef SUPLA_ESP_SSLCLIENT
  NxSecureClient secure{16384};
#else
  NxSecureClient secure;
#endif
};
#endif
