#include "local_web_server_parameter.h"

namespace Supla {
namespace Html {

LocalWebServerParameter::LocalWebServerParameter()
    : CustomCheckboxParameter(LocalWebServerTag,
                               "Enable local web server after network connection",
                               1) {
}

}  // namespace Html
}  // namespace Supla
