#pragma once

#ifdef SUPLA_OUTPUT_PROTECTION

#include <stdint.h>
#include <supla/action_handler.h>

namespace Supla { class WebSender; }

namespace OutputProtection {
void load();
void bind();
void registerOutput(uint8_t channel, Supla::ActionHandler *output);
bool hasOutputs();
void send(Supla::WebSender *sender);
bool handle(const char *key, const char *value);
bool save();
}  // namespace OutputProtection

#endif
