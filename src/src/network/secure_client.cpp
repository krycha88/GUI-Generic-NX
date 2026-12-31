// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#if defined(ARDUINO_ARCH_ESP32) && defined(SUPLA_ESP_SSLCLIENT)
#include "secure_client.h"

#include <atomic>
#include <esp_random.h>
#include <esp_sntp.h>
#include <errno.h>
#include <lwip/sockets.h>
#include <memory>
#include <new>
#include <sys/poll.h>
#include <time.h>
#include <ESP_SSLClient.h>

#if defined(SUPLA_LUA) && CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
#define SUPLA_LUA_TLS_BUNDLE
namespace {
extern const uint8_t bundleStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t bundleEnd[] asm("_binary_x509_crt_bundle_end");

// ESP-IDF 5.5 stores offsets, then pairs of DER names and public keys in flash.
bool loadIssuer(const uint8_t *issuer, bssl::PublicKey &key, br_x509_trust_anchor &anchor) {
  const size_t size = bundleEnd - bundleStart;
  if (size < 4) return false;
  uint32_t tableSize;
  memcpy(&tableSize, bundleStart, 4);
  if (tableSize > size || tableSize % 4) return false;
  for (size_t i = 0; i < tableSize; i += 4) {
    uint32_t offset;
    memcpy(&offset, bundleStart + i, 4);
    if (offset < tableSize || offset > size - 4) return false;
    uint16_t lengths[2];
    memcpy(lengths, bundleStart + offset, 4);
    if (size_t(lengths[0]) + lengths[1] > size - offset - 4) return false;
    const uint8_t *name = bundleStart + offset + 4;
    br_sha256_context hash;
    uint8_t digest[32];
    br_sha256_init(&hash);
    br_sha256_update(&hash, name, lengths[0]);
    br_sha256_out(&hash, digest);
    if (memcmp(digest, issuer, sizeof(digest))) continue;
    if (!key.parse(name + lengths[0], lengths[1])) return false;
    anchor.dn = {const_cast<uint8_t *>(name), lengths[0]};
    anchor.flags = BR_X509_TA_CA;
    if (const auto *rsa = key.getRSA()) {
      anchor.pkey.key_type = BR_KEYTYPE_RSA;
      anchor.pkey.key.rsa = *rsa;
    } else if (const auto *ec = key.getEC()) {
      anchor.pkey.key_type = BR_KEYTYPE_EC;
      anchor.pkey.key.ec = *ec;
    } else {
      return false;
    }
    return true;
  }
  return false;
}

// ESP_SSLClient 3.1.4 checks the issuer on the final byte without consulting dynamic anchors.
void appendWithBundle(const br_x509_class **ctx, const uint8_t *data, size_t length) {
  auto &verifier = *reinterpret_cast<br_x509_minimal_context *>(ctx);
  if (verifier.err || !length) return;
  auto &received = *static_cast<size_t *>(verifier.trust_anchor_dynamic_ctx);
  received += length;
  if (received != verifier.cert_length) return br_x509_minimal_vtable.append(ctx, data, length);
  received = 0;
  if (length > 1) br_x509_minimal_vtable.append(ctx, data, length - 1);
  if (verifier.err) return;

  bssl::PublicKey key;
  br_x509_trust_anchor anchor{};
  if (loadIssuer(verifier.saved_dn_hash, key, anchor)) {
    verifier.trust_anchors = &anchor;
    verifier.trust_anchors_num = 1;
  }
  br_x509_minimal_vtable.append(ctx, data + length - 1, 1);
  verifier.trust_anchors = nullptr;
  verifier.trust_anchors_num = 0;
}

const br_x509_class bundleVerifier = [] {
  auto table = br_x509_minimal_vtable;
  table.append = appendWithBundle;
  return table;
}();
}  // namespace
#endif

bool NxSecureClient::clockReady() {
  // SUPLA normally supplies the clock only after TLS registration.
  static std::atomic<bool> startedHere{false};
  if (time(nullptr) >= ESP_SSLCLIENT_VALID_TIMESTAMP) {
    if (startedHere.exchange(false)) esp_sntp_stop();
    return true;
  }
  if (!esp_sntp_enabled() && !startedHere.exchange(true)) {
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
#if CONFIG_LWIP_SNTP_MAX_SERVERS > 1
    esp_sntp_setservername(1, "time.nist.gov");
#endif
    esp_sntp_init();
  }
  return false;
}

int NxSecureClient::connect(IPAddress ip, uint16_t port, int32_t timeout) {
  char host[46];
  if (!lwip_inet_ntop(ip.type() == IPv4 ? AF_INET : AF_INET6, rawIPAddress(ip), host, sizeof(host)))
    return 0;
  return connect(host, port, timeout);
}

struct NxSecureClient::Handshake {
  bssl::X509List roots;
  std::unique_ptr<br_x509_minimal_context> verifier;
  std::unique_ptr<bssl::br_x509_insecure_context> unverified;
#ifdef SUPLA_LUA_TLS_BUNDLE
  size_t certBytes = 0;
#endif
};

struct NxSecureClient::Session {
  br_ssl_client_context client{};
  std::unique_ptr<Handshake> handshake;
  std::unique_ptr<uint8_t[]> input;
  uint8_t output[512 + BR_SSL_BUFSIZE_OUTPUT - 16384];
  size_t pending = 0;

  void finishHandshake() {
    // ESP_SSLClient disables renegotiation, so only the initial handshake needs X.509.
    br_ssl_engine_set_x509(&client.eng, nullptr);
    handshake.reset();
  }
};

int NxSecureClient::fail(int code) {
  error = code;
  stop();
  return 0;
}

int NxSecureClient::tlsError() const {
  if (error) return error;
  const int code = br_ssl_engine_last_error(&tls->client.eng);
  return code ? code : EndOfStream;
}

int NxSecureClient::connect(const char *host, uint16_t port, int32_t timeout) {
  stop();
  error = 0;
  if (!insecure && !clockReady()) return fail(BR_ERR_X509_TIME_UNKNOWN);
  if (!tcp.connect(host, port, timeout)) return fail(Tcp);
  if (!initTls(host, receiveSize) || !sendAll(nullptr, 0)) return 0;
  tls->finishHandshake();
  ioTimeout = timeout > 0 ? timeout : handshakeMs;
  return 1;
}

bool NxSecureClient::beginHandshake(int socket, const char *host, uint16_t inputSize) {
  stop();
  error = 0;
  borrowedFd = socket;
  if (!insecure && !ca) return fail(InvalidCA);
  return initTls(host, inputSize);
}

bool NxSecureClient::initTls(const char *host, uint16_t inputSize) {
  tls = new (std::nothrow) Session;
  if (!tls) return fail(NoMemory);
  const size_t bufferSize = inputSize + BR_SSL_BUFSIZE_INPUT - 16384;
  tls->input.reset(new (std::nothrow) uint8_t[bufferSize]);
  tls->handshake.reset(new (std::nothrow) Handshake);
  if (!tls->input || !tls->handshake) return fail(NoMemory);
  auto &handshake = *tls->handshake;
  auto &engine = tls->client.eng;
  bssl::br_ssl_client_base_init(&tls->client, suites_P, sizeof(suites_P) / sizeof(suites_P[0]));
  if (insecure) {
    auto &unverified = handshake.unverified;
    static const br_x509_class decoder = {
        sizeof(bssl::br_x509_insecure_context), bssl::insecure_start_chain,
        bssl::insecure_start_cert, bssl::insecure_append, bssl::insecure_end_cert,
        bssl::insecure_end_chain, bssl::insecure_get_pkey};
    unverified.reset(new (std::nothrow) bssl::br_x509_insecure_context{});
    if (!unverified) return fail(NoMemory);
    unverified->vtable = &decoder;
    br_ssl_engine_set_x509(&engine, &unverified->vtable);
  } else {
    auto &roots = handshake.roots;
    auto &verifier = handshake.verifier;
    if (ca && (!roots.append(ca) || !roots.getCount())) return fail(InvalidCA);
    verifier.reset(new (std::nothrow) br_x509_minimal_context);
    if (!verifier) return fail(NoMemory);
    br_x509_minimal_init(verifier.get(), &br_sha256_vtable, roots.getTrustAnchors(), roots.getCount());
    br_x509_minimal_set_rsa(verifier.get(), br_ssl_engine_get_rsavrfy(&engine));
    br_x509_minimal_set_ecdsa(verifier.get(), br_ssl_engine_get_ec(&engine), br_ssl_engine_get_ecdsa(&engine));
    bssl::br_x509_minimal_install_hashes(verifier.get());
    const time_t now = time(nullptr);
    if (now < ESP_SSLCLIENT_VALID_TIMESTAMP) return fail(BR_ERR_X509_TIME_UNKNOWN);
    br_x509_minimal_set_time(verifier.get(), now / 86400 + 719528, now % 86400);
    if (!ca) {
#ifdef SUPLA_LUA_TLS_BUNDLE
      verifier->trust_anchor_dynamic_ctx = &handshake.certBytes;
      verifier->vtable = &bundleVerifier;
#else
      return fail(MissingBundle);
#endif
    }
    br_ssl_engine_set_x509(&engine, &verifier->vtable);
  }

  br_ssl_engine_set_versions(&engine, BR_TLS12, BR_TLS12);
  br_ssl_engine_set_buffers_bidi(&engine, tls->input.get(), bufferSize, tls->output, sizeof(tls->output));
  uint8_t seed[32];
  esp_fill_random(seed, sizeof(seed));
  br_ssl_engine_inject_entropy(&engine, seed, sizeof(seed));
  if (!br_ssl_client_reset(&tls->client, host, 0)) return fail(Setup);
  ioTimeout = handshakeMs;
  ioStart = millis();
  return true;
}

// Like AsyncClient::transmit, -1 means pending and 0 means the connection failed.
int NxSecureClient::handshakeStep(bool &progress) {
  progress = false;
  if (!tls) return 0;
  if (millis() - ioStart >= ioTimeout) return fail(Timeout);
  auto &engine = tls->client.eng;
  for (int step = 0; step < 8; ++step) {
    const unsigned state = br_ssl_engine_current_state(&engine);
    if (state & BR_SSL_CLOSED) return fail(tlsError());
    if (state & BR_SSL_SENDAPP) {
      tls->finishHandshake();
      return 1;
    }
    const int count = transferRecord(state & BR_SSL_SENDREC);
    if (count <= 0) return count;
    progress = true;
  }
  return -1;
}

// BearSSL retries on zero. The caller releases the session after the engine returns.
int NxSecureClient::transfer(uint8_t *data, size_t size, bool sending, bool wait) {
  const int socket = fd();
  if (wait) {
    const uint32_t elapsed = millis() - ioStart;
    pollfd event{socket, static_cast<short>(sending ? POLLOUT : POLLIN), 0};
    const int ready = elapsed >= ioTimeout ? 0 : poll(&event, 1, ioTimeout - elapsed);
    if (ready < 0 && errno == EINTR) return 0;
    if (ready <= 0) {
      error = ready ? Transport : Timeout;
      return -1;
    }
  }
  const int count = sending ? ::send(socket, data, size, MSG_DONTWAIT)
                            : ::recv(socket, data, size, MSG_DONTWAIT);
  if (count > 0) return count;
  if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return 0;
  error = count == 0 && !sending ? EndOfStream : Transport;
  return -1;
}

int NxSecureClient::transferRecord(bool sending) {
  auto &engine = tls->client.eng;
  size_t length;
  auto *buf = sending ? br_ssl_engine_sendrec_buf(&engine, &length)
                      : br_ssl_engine_recvrec_buf(&engine, &length);
  if (!buf) return sending ? fail(tlsError()) : -1;
  const int count = transfer(buf, length, sending, false);
  if (!count) return -1;
  if (count < 0) return fail(error == EndOfStream && !tls->handshake ? 0 : error);
  if (sending) br_ssl_engine_sendrec_ack(&engine, count);
  else br_ssl_engine_recvrec_ack(&engine, count);
  return count;
}

const char *NxSecureClient::describeError(int code) {
  switch (code) {
    case 0: return "";
    case Tcp: return "TCP connect failed";
    case NoMemory: return "no memory for TLS";
    case InvalidCA: return "CA certificate parsing failed";
    case MissingBundle: return "CA bundle unavailable";
    case EndOfStream: return "TLS connection closed";
    case Timeout: return "TLS timeout";
    case Transport: return "TLS socket error";
    case Setup: return "TLS setup failed";
    case BR_ERR_TOO_LARGE: return "TLS record too large";
    case BR_ERR_X509_TIME_UNKNOWN: return "waiting for clock sync";
    case BR_ERR_X509_EXPIRED: return "certificate outside validity period";
    case BR_ERR_X509_DN_MISMATCH: return "certificate issuer mismatch in chain";
    case BR_ERR_X509_BAD_SERVER_NAME: return "certificate hostname mismatch";
    case BR_ERR_X509_NOT_TRUSTED: return "untrusted certificate";
    default: return "BearSSL error";
  }
}

int NxSecureClient::lastError(char *text, size_t size) const {
  snprintf(text, size, "%s", describeError(error));
  return error;
}

void NxSecureClient::stop() {
  delete tls;
  tls = nullptr;
  borrowedFd = -1;
  tcp.stop();
}

uint8_t NxSecureClient::connected() {
  return available() > 0 || (tls && (borrowedFd >= 0 || tcp.connected()));
}

int NxSecureClient::available() {
  if (!tls) return 0;
  auto &engine = tls->client.eng;
  size_t length = 0;
  // A record normally takes two reads, one for its header and one for the body.
  for (int step = 0; step < 2; ++step) {
    const int count = transferRecord(false);
    if (count < 0) break;
    if (!count) return 0;
  }
  if (br_ssl_engine_current_state(&engine) & BR_SSL_CLOSED)
    return fail(br_ssl_engine_last_error(&engine));
  if (br_ssl_engine_recvapp_buf(&engine, &length)) return length;
  if (idleMs && millis() - lastData >= idleMs) return fail(Timeout);
  return 0;
}

int NxSecureClient::read(uint8_t *data, size_t size) {
  if (!size) return 0;
  if (!available()) return tls ? 0 : -1;
  size_t count;
  auto *buf = br_ssl_engine_recvapp_buf(&tls->client.eng, &count);
  if (count > size) count = size;
  memcpy(data, buf, count);
  br_ssl_engine_recvapp_ack(&tls->client.eng, count);
  if (idleMs) lastData = millis();
  return count;
}

int NxSecureClient::read() {
  uint8_t byte;
  return read(&byte, 1) == 1 ? byte : -1;
}

int NxSecureClient::peek() {
  if (!available()) return -1;
  size_t count;
  return br_ssl_engine_recvapp_buf(&tls->client.eng, &count)[0];
}

bool NxSecureClient::sendAll(const uint8_t *data, size_t size) {
  if (!tls || borrowedFd >= 0) return false;
  br_sslio_context io;
  br_sslio_init(&io, &tls->client.eng,
      [](void *ctx, unsigned char *buf, size_t len) {
        return static_cast<NxSecureClient *>(ctx)->transfer(buf, len, false, true);
      }, this,
      [](void *ctx, const unsigned char *buf, size_t len) {
        return static_cast<NxSecureClient *>(ctx)->transfer(const_cast<uint8_t *>(buf), len, true, true);
      }, this);
  ioStart = millis();
  if ((size && br_sslio_write_all(&io, data, size) < 0) || br_sslio_flush(&io) < 0)
    return fail(tlsError());
  if (size || tls->handshake) lastData = millis();
  return true;
}

size_t NxSecureClient::write(const uint8_t *data, size_t size) {
  return size && sendAll(data, size) ? size : 0;
}

void NxSecureClient::flush() {
  sendAll(nullptr, 0);
}

// AsyncClient retries the same plaintext on -1. Only acknowledge it once
// the last byte of this encrypted record has reached the socket.
int NxSecureClient::tryWrite(const uint8_t *data, size_t size) {
  if (!tls || !size) return 0;
  auto &engine = tls->client.eng;
  size_t length;
  if (!tls->pending) {
    auto *buf = br_ssl_engine_sendapp_buf(&engine, &length);
    if (!buf) return fail(tlsError());
    tls->pending = size < length ? size : length;
    memcpy(buf, data, tls->pending);
    br_ssl_engine_sendapp_ack(&engine, tls->pending);
    br_ssl_engine_flush(&engine, 0);
  }
  const int count = transferRecord(true);
  if (count <= 0) return count;
  if (br_ssl_engine_current_state(&engine) & BR_SSL_CLOSED) return fail(tlsError());
  if (br_ssl_engine_sendrec_buf(&engine, &length)) return -1;
  const int sent = tls->pending;
  tls->pending = 0;
  return sent;
}
#endif
