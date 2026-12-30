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
#include <esp_crt_bundle.h>
#include <esp_err.h>
#include <esp_http_client.h>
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
  esp_err_t error = ESP_OK;
  esp_err_t tlsError = ESP_OK;
  int tlsCode = 0;
  int tlsFlags = 0;
  char *data = nullptr;
  size_t size = 0;
  char url[513];
  char form[1025];
  bool post;

  void release() {
    if (owners.fetch_sub(1) == 1) {
      free(data);
      delete this;
    }
  }
};

namespace {
std::atomic<bool> busy{false};

void fetch(void *arg) {
  auto *r = static_cast<HttpRequest *>(arg);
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
    if (r->failure || r->owners.load() < 2) return ESP_FAIL;
    const size_t end = r->size + event->data_len;
    auto *data = end > MaxResponse ? nullptr : static_cast<char *>(realloc(r->data, end));
    if (!data) {
      r->failure = end > MaxResponse ? "response exceeds 16 KiB" : "no memory for response";
      return ESP_FAIL;
    }
    r->data = data;
    memcpy(data + r->size, event->data, event->data_len);
    r->size = end;
    return ESP_OK;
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
  } else if (r->error != ESP_OK) {
    const int used = snprintf(reason, sizeof(reason), "%s (0x%X)",
                              esp_err_to_name(r->error), static_cast<unsigned>(r->error));
    if (used > 0 && size_t(used) < sizeof(reason) &&
        (r->tlsError != ESP_OK || r->tlsCode || r->tlsFlags)) {
      snprintf(reason + used, sizeof(reason) - used, " TLS 0x%X/%d flags 0x%X",
               static_cast<unsigned>(r->tlsError), r->tlsCode, static_cast<unsigned>(r->tlsFlags));
    }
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
  if (!request_->started) {
    request_->started = true;
    if (!busy.exchange(true)) {
      request_->owners.fetch_add(1);
      if (xTaskCreate(fetch, "NX Lua HTTPS", 8192, request_, tskIDLE_PRIORITY + 1, nullptr) == pdPASS)
        return true;
      request_->failure = "HTTPS task creation failed";
      request_->release();
      busy.store(false);
    } else {
      request_->failure = "HTTPS busy";
    }
  }
  if (request_->owners.load() != 1) return true;
  lua_pushcfunction(state_, deliverHttp);
  return capture(lua_pcall(state_, 0, 0, 0));
}
}  // namespace NxLua
#endif
