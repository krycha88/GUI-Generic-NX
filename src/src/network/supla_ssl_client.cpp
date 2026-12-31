// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#if defined(ARDUINO_ARCH_ESP32) && defined(SUPLA_ESP_SSLCLIENT)
#include "secure_client.h"

#include <bssl/bearssl_x509.h>
#include <errno.h>
#include <fcntl.h>
#include <lwip/sockets.h>
#include <new>
#include <supla/network/esp32_tcp_abort.h>
#include <supla/network/esp_async_client.h>
#include <sys/poll.h>
#include <unistd.h>

namespace Supla {
namespace {
class SslClient final : public EspAsyncClient {
 public:
  ~SslClient() override { stop(); }

  bool isSecure() const override { return sslEnabled && connectionReady() && client.fd() >= 0; }
  int available() override {
    if (!sslEnabled) return EspAsyncClient::available();
    return connectionReady() ? client.available() : 0;
  }

 protected:
  ConnectResult startTransport(const char *host, uint16_t port) override {
    if (!sslEnabled) return EspAsyncClient::startTransport(host, port);
    remotePort = port;
    noteProgress(kDnsTimeoutMs);
    if (rootCACert) NxSecureClient::clockReady();
    if (!dns.start(host)) return failed(kCannotResolveHostname, ConnectionError::DNS);
    return ConnectResult::Pending;
  }

  ConnectResult pollTransport() override {
    if (!sslEnabled) return EspAsyncClient::pollTransport();
    if (socketFd < 0) {
      if (rootCACert && !NxSecureClient::clockReady()) return ConnectResult::Pending;
      uint32_t address = 0;
      const int resolved = dns.poll(&address);
      if (!resolved) return ConnectResult::Pending;
      if (resolved < 0) return failed(kCannotResolveHostname, ConnectionError::DNS);
      socketFd = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
      if (socketFd < 0 || fcntl(socketFd, F_SETFL, O_NONBLOCK) < 0)
        return failed(kCannotCreateSocket, ConnectionError::UNKNOWN);
      sockaddr_in remote{};
      remote.sin_family = AF_INET;
      remote.sin_addr.s_addr = address;
      remote.sin_port = htons(remotePort);
      if (::connect(socketFd, reinterpret_cast<sockaddr *>(&remote), sizeof(remote)) < 0 &&
          errno != EINPROGRESS && errno != EWOULDBLOCK && errno != EAGAIN)
        return failed(kFailedConnectToHost, ConnectionError::CONNECTION_REFUSED);
      noteProgress();
      return ConnectResult::Pending;
    }
    if (!tlsStarted) {
      pollfd socket{socketFd, POLLOUT, 0};
      const int ready = poll(&socket, 1, 0);
      if (!ready || (ready < 0 && errno == EINTR)) return ConnectResult::Pending;
      int error = 0;
      socklen_t len = sizeof(error);
      if (ready < 0 || !(socket.revents & POLLOUT) ||
          getsockopt(socketFd, SOL_SOCKET, SO_ERROR, &error, &len) || error)
        return failed(kFailedConnectToHost, ConnectionError::CONNECTION_REFUSED);
      sockaddr_in local{};
      len = sizeof(local);
      if (!getsockname(socketFd, reinterpret_cast<sockaddr *>(&local), &len))
        srcIp = local.sin_addr.s_addr;
      if (rootCACert) client.setCACert(rootCACert);
      else client.setInsecure();
      if (!client.beginHandshake(socketFd, connectionHost(), remotePort == 443 ? 4096 : 1024))
        return tlsFailed();
      tlsStarted = true;
      noteProgress();
    }
    bool progress;
    const int result = client.handshakeStep(progress);
    if (!result) return tlsFailed();
    if (progress) noteProgress();
    return result < 0 ? ConnectResult::Pending : ConnectResult::Connected;
  }

  void closeTransport() override {
    dns.cancel();
    if (socketFd < 0) return EspAsyncClient::closeTransport();
    abortTcpConnection(socketFd);
    client.stop();
    ::close(socketFd);
    socketFd = -1;
    tlsStarted = false;
  }

  bool transportConnected() override {
    return sslEnabled ? client.connected() : EspAsyncClient::transportConnected();
  }

  int transmit(const uint8_t *data, size_t size) override {
    if (!sslEnabled) return EspAsyncClient::transmit(data, size);
    if (millis() - writeStarted >= (timeoutMs < 200U ? timeoutMs : 200U)) return 0;
    return client.tryWrite(data, size);
  }

  size_t writeImp(const uint8_t *data, size_t size) override {
    writeStarted = millis();
    return EspAsyncClient::writeImp(data, size);
  }

  int readImp(uint8_t *data, size_t size) override {
    if (!sslEnabled) return EspAsyncClient::readImp(data, size);
    if (!connectionReady() || !size) return -1;
    const int count = client.read(data, size);
    if (count >= 0) return count ? count : -1;
    connectionError_ = ConnectionError::CONNECTION_LOST;
    stop();
    return 0;
  }

 private:
  ConnectResult failed(Failure reason, ConnectionError error, int code = 0) {
    connectionError_ = error;
    setFailure(reason, code);
    return ConnectResult::Failed;
  }

  ConnectResult tlsFailed() {
    const int error = client.errorCode();
    if (error == NxSecureClient::Timeout)
      return failed(kConnectionTimeout, ConnectionError::CONNECTION_TIMEOUT);
    if (error == NxSecureClient::InvalidCA || error == NxSecureClient::MissingBundle)
      return failed(kCaParseFailed, ConnectionError::CERTIFICATE_ERROR);
    if (error == NxSecureClient::NoMemory || error == NxSecureClient::Setup)
      return failed(kTlsSetupFailed, ConnectionError::TLS_ERROR);
    auto cause = ConnectionError::TLS_ERROR;
    if (error >= BR_ERR_X509_INVALID_VALUE && error <= BR_ERR_X509_NOT_TRUSTED)
      cause = ConnectionError::CERTIFICATE_ERROR;
    if (error == BR_ERR_X509_BAD_SERVER_NAME) cause = ConnectionError::HOSTNAME_MISMATCH;
    if (error == BR_ERR_X509_NOT_TRUSTED) cause = ConnectionError::UNTRUSTED_CERTIFICATE;
    return failed(kTlsHandshakeFailed, cause, error > 0 ? error : 0);
  }

  AsyncDns dns;
  NxSecureClient client;
  int socketFd = -1;
  bool tlsStarted = false;
  uint16_t remotePort = 0;
  uint32_t writeStarted = 0;
};
}  // namespace

Client *nxSslClient() {
  auto *client = new (std::nothrow) SslClient;
  if (client) client->setTimeoutMs(3000);
  return client;
}
}  // namespace Supla
#endif
