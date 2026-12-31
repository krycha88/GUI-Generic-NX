// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#if defined(SUPLA_LUA) && defined(ARDUINO_ARCH_ESP32)
#include "lua_vm.h"
#include "lua_build_config.h"

#include <atomic>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <supla/network/network.h>
#ifdef SUPLA_ESP_SSLCLIENT
#include "../network/secure_client.h"
#include <HTTPClient.h>
#include <bssl/bearssl_x509.h>
#else
#include <esp_crt_bundle.h>
#include <esp_err.h>
#include <esp_http_client.h>
#include <esp_tls_errors.h>
#endif
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

extern "C" {
#include "vendor/lauxlib.h"
}

namespace NxLua {
struct HttpRequest {
  std::atomic<unsigned> owners{1};
  bool started = false;
  int status = 0;
  const char *failure = nullptr;
  uint32_t queuedAt = 0;
#ifdef SUPLA_ESP_SSLCLIENT
  int error = 0;
  int tlsError = 0;
#else
  uint32_t attemptAt = 0;
  esp_err_t error = ESP_OK;
  esp_err_t tlsError = ESP_OK;
  int tlsCode = 0;
  int tlsFlags = 0;
#endif
  char *data = nullptr;
  size_t size = 0;
  char url[513];
  char form[1025];
  bool post;

  size_t append(const void *bytes, size_t count) {
    if (failure || owners.load() < 2 || !count) return 0;
    if (count > MaxResponse - size) {
      failure = "response exceeds 16 KiB";
      return 0;
    }
    auto *next = static_cast<char *>(realloc(data, size + count));
    if (!next) {
      failure = "no memory for response";
      return 0;
    }
    data = next;
    memcpy(data + size, bytes, count);
    size += count;
    return count;
  }

  void release() {
    if (owners.fetch_sub(1) == 1) {
      free(data);
      delete this;
    }
  }
};

namespace {
std::atomic<bool> busy{false};

#ifdef SUPLA_ESP_SSLCLIENT
class ResponseStream final : public Stream {
 public:
  explicit ResponseStream(HttpRequest *request) : request(request) {}
  size_t write(const uint8_t *bytes, size_t count) override { return request->append(bytes, count); }
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}

 private:
  HttpRequest *request;
};

void perform(HttpRequest *r) {
  NxSecureClient client;
  client.setIdleTimeout(10000);
  HTTPClient http;
  http.setReuse(false);
  http.setConnectTimeout(10000);
  http.setTimeout(10000);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(client, r->url)) {
    r->failure = "HTTP initialization failed";
    return;
  }
  if (r->post) http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  const int status = r->post ? http.POST(reinterpret_cast<uint8_t *>(r->form), strlen(r->form)) : http.GET();
  int result = status;
  if (status > 0) {
    const int length = http.getSize();
    if (length > static_cast<int>(MaxResponse)) {
      r->failure = "response exceeds 16 KiB";
    } else if (length != 0 && status != 204 && status != 304) {
      ResponseStream response(r);
      result = http.writeToStream(&response);
      if (result >= 0 && length >= 0 && result != length) r->failure = "incomplete response";
    }
  }
  r->tlsError = client.errorCode();
  if (!r->failure && !r->tlsError) {
    if (result < 0) r->error = result;
    else if (status > 0) r->status = status;
    else r->failure = "missing HTTP status";
  }
  http.end();
}
#else
void perform(HttpRequest *r) {
  esp_http_client_config_t config{};
  config.url = r->url;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.disable_auto_redirect = true;
  config.timeout_ms = 10000;
  config.transport_type = HTTP_TRANSPORT_OVER_SSL;
  config.method = r->post ? HTTP_METHOD_POST : HTTP_METHOD_GET;
  config.user_data = r;
  config.event_handler = [](esp_http_client_event_t *event) -> esp_err_t {
    if (event->event_id != HTTP_EVENT_ON_DATA || event->data_len <= 0) return ESP_OK;
    auto *r = static_cast<HttpRequest *>(event->user_data);
    return r->append(event->data, event->data_len) ? ESP_OK : ESP_FAIL;
  };
  auto client = esp_http_client_init(&config);
  if (!client) {
    r->failure = "esp_http_client_init failed";
  } else {
    if (r->post) {
      r->error = esp_http_client_set_header(client, "Content-Type", "application/x-www-form-urlencoded");
      if (r->error == ESP_OK)
        r->error = esp_http_client_set_post_field(client, r->form, strlen(r->form));
    }
    if (r->error == ESP_OK) {
      r->error = esp_http_client_perform(client);
      if (r->error == ESP_ERR_HTTP_CONNECT)
        r->tlsError = esp_http_client_get_and_clear_last_tls_error(client, &r->tlsCode, &r->tlsFlags);
    }
    if (!r->failure && r->error == ESP_OK) {
      if (!esp_http_client_is_complete_data_received(client)) {
        r->failure = "incomplete response";
      } else {
        const int status = esp_http_client_get_status_code(client);
        if (status > 0) r->status = status;
        else r->failure = "missing HTTP status";
      }
    }
    esp_http_client_cleanup(client);
  }
}
#endif

void fetch(void *arg) {
  auto *r = static_cast<HttpRequest *>(arg);
  perform(r);
  busy.store(false);
  r->release();
  vTaskDelete(nullptr);
}
}  // namespace

void Vm::releaseHttp() {
  if (request_) request_->release();
  request_ = nullptr;
}

int Vm::http(lua_State *state) {
  auto &vm = self(state);
  if (vm.initializing_ || vm.evaluating_) return luaL_error(state, "HTTP outside callback");
  size_t urlLen, formLen = 0;
  const char *url = luaL_checklstring(state, 1, &urlLen);
  const char *form = lua_isnil(state, 2) ? nullptr : luaL_checklstring(state, 2, &formLen);
  luaL_checktype(state, 3, LUA_TFUNCTION);
  luaL_argcheck(state, urlLen > 8 && urlLen < sizeof(HttpRequest::url) &&
                !strncmp(url, "https://", 8) && strcspn(url, "\r\n\t ") == urlLen,
                1, "invalid HTTPS URL");
  luaL_argcheck(state, formLen < sizeof(HttpRequest::form) &&
                (!form || strlen(form) == formLen), 2, "invalid form");
  if (vm.simulation_ || vm.request_ || busy.load()) {
    lua_pushboolean(state, false);
    return 1;
  }
  lua_pushvalue(state, 3);
  vm.httpRef_ = luaL_ref(state, LUA_REGISTRYINDEX);
  auto *r = vm.request_ = new (std::nothrow) HttpRequest;
  if (r) {
    r->queuedAt = vm.clock_();
    memcpy(r->url, url, urlLen + 1);
    r->post = form != nullptr;
    if (form) memcpy(r->form, form, formLen + 1);
  } else {
    luaL_unref(state, LUA_REGISTRYINDEX, vm.httpRef_);
  }
  lua_pushboolean(state, r != nullptr);
  return 1;
}

int Vm::deliverHttp(lua_State *state) {
  auto &vm = self(state);
  const auto *r = vm.request_;
  char reason[80]{};
  if (r->failure) {
    snprintf(reason, sizeof(reason), "%s", r->failure);
#ifdef SUPLA_ESP_SSLCLIENT
  } else if (r->tlsError) {
    snprintf(reason, sizeof(reason), "%s (%d)", NxSecureClient::describeError(r->tlsError), r->tlsError);
  } else if (r->error) {
    snprintf(reason, sizeof(reason), "HTTPClient error %d", r->error);
#else
  } else if (r->error != ESP_OK) {
    const int used = snprintf(reason, sizeof(reason), "%s (0x%X)",
                              esp_err_to_name(r->error), static_cast<unsigned>(r->error));
    if (used > 0 && size_t(used) < sizeof(reason) &&
        (r->tlsError != ESP_OK || r->tlsCode || r->tlsFlags)) {
      snprintf(reason + used, sizeof(reason) - used, " TLS 0x%X/%d flags 0x%X",
               static_cast<unsigned>(r->tlsError), r->tlsCode, static_cast<unsigned>(r->tlsFlags));
    }
#endif
  }
  lua_rawgeti(state, LUA_REGISTRYINDEX, vm.httpRef_);
  luaL_unref(state, LUA_REGISTRYINDEX, vm.httpRef_);
  lua_pushcfunction(state, [](lua_State *L) -> int {
    const auto *response = self(L).request_;
    lua_pushinteger(L, response->status);
    if (response->status) {
      lua_pushlstring(L, response->data ? response->data : "", response->size);
      return 2;
    }
    lua_pushnil(L);
    lua_pushstring(L, static_cast<const char *>(lua_touserdata(L, 1)));
    return 3;
  });
  lua_pushlightuserdata(state, reason);
  int args = r->status ? 2 : 3;
  if (lua_pcall(state, 1, args, 0) != LUA_OK) {
    if (!reason[0]) snprintf(reason, sizeof(reason), "Lua response allocation failed");
    lua_pushinteger(state, 0);
    lua_pushnil(state);
    lua_rotate(state, -3, -1);
    args = 3;
  }
  vm.releaseHttp();
  if (reason[0]) vm.log_[0] = 0;
  lua_call(state, args, 0);
  if (reason[0] && !strstr(vm.log_, reason)) {
    const size_t used = strlen(vm.log_);
    if (used && used + 1 + strlen(reason) < sizeof(vm.log_))
      snprintf(vm.log_ + used, sizeof(vm.log_) - used, "\n%s", reason);
    else
      snprintf(vm.log_, sizeof(vm.log_), "HTTP 0\n%s", reason);
  }
  return 0;
}

bool Vm::pollHttp() {
  if (request_->started && request_->owners.load() != 1) return true;
  const uint32_t now = clock_();
  const bool canWait = now - request_->queuedAt < 30000;
#ifndef SUPLA_ESP_SSLCLIENT
  if (request_->started && canWait && !request_->post &&
      request_->tlsError == ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME) {
    if (now - request_->attemptAt < 5000) return true;
    request_->started = false;
    request_->error = request_->tlsError = ESP_OK;
    request_->tlsCode = request_->tlsFlags = 0;
  }
#endif
  if (!request_->started) {
    if (!Supla::Network::IsReady()) {
      if (canWait) return true;
      request_->failure = "network not ready";
#ifdef SUPLA_ESP_SSLCLIENT
    } else if (!NxSecureClient::clockReady()) {
      if (canWait) return true;
      request_->tlsError = BR_ERR_X509_TIME_UNKNOWN;
#endif
    } else if (busy.exchange(true)) {
      request_->failure = "HTTPS busy";
    } else {
      request_->started = true;
#ifndef SUPLA_ESP_SSLCLIENT
      request_->attemptAt = now;
#endif
      request_->owners.fetch_add(1);
      if (xTaskCreate(fetch, "NX Lua HTTPS", 8192, request_, tskIDLE_PRIORITY + 1, nullptr) == pdPASS)
        return true;
      request_->failure = "HTTPS task creation failed";
      request_->release();
      busy.store(false);
    }
  }
  lua_pushcfunction(state_, deliverHttp);
  return capture(lua_pcall(state_, 0, 0, 0));
}
}  // namespace NxLua
#endif
