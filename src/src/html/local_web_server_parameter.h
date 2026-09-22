#pragma once

#include <supla/network/html/custom_checkbox_parameter.h>

namespace Supla {
namespace Html {

constexpr char LocalWebServerTag[] = "local_web_server";

class LocalWebServerParameter : public CustomCheckboxParameter {
 public:
  LocalWebServerParameter();
};

}  // namespace Html
}  // namespace Supla
