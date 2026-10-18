// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

class RequestString : public std::string {
 public:
  RequestString(const std::string& value) : std::string(value) {}
  void toCharArray(char* output, size_t size) const {
    if (!size) return;
    const size_t count = length() < size - 1 ? length() : size - 1;
    std::memcpy(output, data(), count);
    output[count] = '\0';
  }
};

class ESPWebServer {
 public:
  std::vector<std::pair<std::string, std::string>> parameters;
  std::string path = "/";
  const std::string& uri() const { return path; }
  int args() const { return static_cast<int>(parameters.size()); }
  const std::string& argName(int index) const { return parameters.at(index).first; }
  const std::string& arg(int index) const { return parameters.at(index).second; }
  RequestString arg(const char* name) const {
    for (const auto& field : parameters) if (field.first == name) return field.second;
    return std::string();
  }
  bool hasArg(const char* name) const {
    for (const auto& field : parameters) if (field.first == name) return true;
    return false;
  }
};

namespace Supla {
class WebSender {
 public:
  virtual ~WebSender() = default;
  virtual void send(const char*, int = -1) = 0;
};
}
