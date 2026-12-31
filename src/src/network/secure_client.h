// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef ARDUINO_ARCH_ESP32
#ifdef SUPLA_ESP_SSLCLIENT
#include <NetworkClient.h>

// The builder also passes this ESP8266-only flag to ESP32 builds.
#pragma push_macro("BEARSSL_SSL_BASIC")
#undef BEARSSL_SSL_BASIC
#include <ESP_SSLClient.h>
#pragma pop_macro("BEARSSL_SSL_BASIC")

class NxSecureClient final : public NetworkClient {
 public:
  enum Error {
    Tcp = -1, NoMemory = -2, InvalidCA = -3, MissingBundle = -4,
    EndOfStream = -5, Timeout = -6, Transport = -7, Setup = -8
  };
  explicit NxSecureClient(uint16_t receiveSize = 4096) : receiveSize(receiveSize) {}
  ~NxSecureClient() { stop(); }
  NxSecureClient(const NxSecureClient &) = delete;
  NxSecureClient &operator=(const NxSecureClient &) = delete;

  void setInsecure() { insecure = true; }
  void setCACert(const char *cert) { ca = cert; insecure = false; }
  void setHandshakeTimeout(unsigned seconds) { handshakeMs = seconds * 1000; }
  void setIdleTimeout(uint32_t ms) { idleMs = ms; }
  static bool clockReady();
  int errorCode() const { return error; }
  static const char *describeError(int code);
  int lastError(char *text, size_t size) const;
  bool beginHandshake(int socket, const char *host, uint16_t inputSize);
  int handshakeStep(bool &progress);
  int tryWrite(const uint8_t *data, size_t size);
  int connect(const char *host, uint16_t port, int32_t timeout) override;
  int connect(const char *host, uint16_t port) override { return connect(host, port, _timeout); }
  int connect(IPAddress ip, uint16_t port, int32_t timeout) override;
  int connect(IPAddress ip, uint16_t port) override { return connect(ip, port, _timeout); }
  int fd() const override { return borrowedFd >= 0 ? borrowedFd : tcp.fd(); }
  uint8_t connected() override;
  operator bool() override { return connected(); }
  int available() override;
  int read(uint8_t *data, size_t size) override;
  int read() override;
  int peek() override;
  size_t write(const uint8_t *data, size_t size) override;
  size_t write(uint8_t data) override { return write(&data, 1); }
  void flush() override;
  void stop() override;

 private:
  struct Session;
  struct Handshake;
  bool initTls(const char *host, uint16_t inputSize);
  bool sendAll(const uint8_t *data, size_t size);
  int transfer(uint8_t *data, size_t size, bool sending, bool wait);
  int transferRecord(bool sending);
  int fail(int code);
  int tlsError() const;
  NetworkClient tcp;
  int borrowedFd = -1;
  Session *tls = nullptr;
  const char *ca = nullptr;
  int error = 0;
  uint32_t ioStart = 0;
  uint32_t ioTimeout = 0;
  uint32_t handshakeMs = 10000;
  uint32_t idleMs = 0;
  uint32_t lastData = 0;
  uint16_t receiveSize;
  bool insecure = false;
};
#else
#include <WiFiClientSecure.h>
using NxSecureClient = WiFiClientSecure;
#endif
#endif
