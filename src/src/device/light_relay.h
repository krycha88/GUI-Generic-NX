// SPDX-FileCopyrightText: 2027 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#ifdef SUPLA_RELAY
#include <Arduino.h>
#include <supla/control/light_relay.h>
#include <supla/storage/config.h>
#include <supla/storage/storage.h>
#include <string.h>

class NxLightRelay final : public Supla::Control::LightRelay {
 public:
  explicit NxLightRelay(Supla::Io::IoPin output) : LightRelay(output) {
    channel.setFuncList(0xFF ^ SUPLA_BIT_FUNC_CONTROLLINGTHEROLLERSHUTTER);
    channel.unsetFlag(SUPLA_CHANNEL_FLAG_LIGHTSOURCELIFESPAN_SETTABLE);
    turnOnTimestamp = 0;
  }

  void onFunctionChange(uint32_t previous, uint32_t current) override {
    Relay::onFunctionChange(previous, current);
    if (isLight(previous) == isLight(current)) return;
    if (isLight(current)) {
      channel.setFlag(SUPLA_CHANNEL_FLAG_LIGHTSOURCELIFESPAN_SETTABLE);
      turnOnTimestamp = millis();
      if (savedSeconds == turnOnSecondsCumulative) syncUsage(false);
    } else {
      channel.unsetFlag(SUPLA_CHANNEL_FLAG_LIGHTSOURCELIFESPAN_SETTABLE);
      saveUsage();
    }
  }

  void iterateAlways() override {
    if (!isLight(channel.getDefaultFunction()) || !isFullyInitialized()) {
      Relay::iterateAlways();
      return;
    }
    LightRelay::iterateAlways();
    if (millis() - lastSaveMs >= 30UL * 60 * 1000) saveUsage();
  }

  void handleGetChannelState(TDSC_ChannelState *state) override {
    if (isLight(channel.getDefaultFunction()))
      LightRelay::handleGetChannelState(state);
    else
      Relay::handleGetChannelState(state);
  }

  int handleCalcfgFromServer(TSD_DeviceCalCfgRequest *request) override {
    if (!isLight(channel.getDefaultFunction()) || !request ||
        request->Command != SUPLA_CALCFG_CMD_SET_LIGHTSOURCE_LIFESPAN)
      return Relay::handleCalcfgFromServer(request);
    const uint16_t previousLife = lifespan;
    const auto previousTime = turnOnSecondsCumulative;
    const int result = LightRelay::handleCalcfgFromServer(request);
    if (result != SUPLA_CALCFG_RESULT_DONE) return result;
    if (previousLife == lifespan && previousTime == turnOnSecondsCumulative) return result;
    if (!syncUsage(true)) {
      lifespan = previousLife;
      turnOnSecondsCumulative = previousTime;
      return SUPLA_CALCFG_RESULT_FALSE;
    }
    if (previousTime != turnOnSecondsCumulative) turnOnTimestamp = millis();
    return result;
  }

  // Keep the existing positional EEPROM layout for all elements.
  void onLoadState() override { Relay::onLoadState(); }
  void onSaveState() override { Relay::onSaveState(); }
  void onSoftReset() override {
    saveUsage();
    Relay::onSoftReset();
  }

  static bool &restorePending() {
    static bool pending = false;
    return pending;
  }

 private:
  static bool isLight(uint32_t function) {
    return function == SUPLA_CHANNELFNC_LIGHTSWITCH || function == SUPLA_CHANNELFNC_STAIRCASETIMER;
  }

  void saveUsage() {
    lastSaveMs = millis();
    if (savedSeconds != turnOnSecondsCumulative) syncUsage(true);
  }

  bool syncUsage(bool write) {
    auto *cfg = Supla::Storage::ConfigInstance();
    const int number = channel.getChannelNumber();
    if (!cfg || number < 0 || number >= SUPLA_CHANNELMAXCOUNT || restorePending()) return false;

    // The high bits hold the version. Each low bit selects one packed record.
    constexpr uint8_t slots = 5;
    constexpr uint8_t version = 1u << slots;
    struct __attribute__((packed)) Usage {
      uint16_t hours;
      int32_t seconds;
    };
    struct __attribute__((packed)) Group {
      uint8_t header;
      Usage entries[slots];
    } group = {version, {}};
    static_assert(sizeof(Group) < 32, "Light usage must stay in supla-dev.cfg");
    char key[SUPLA_CONFIG_MAX_KEY_SIZE];
    snprintf(key, sizeof(key), "lightT%u", static_cast<unsigned>(number) / slots);
    const int size = cfg->getBlobSize(key);
    if (size >= 0 && (size < 1 || size > static_cast<int>(sizeof(group)) ||
                      !cfg->getBlob(key, reinterpret_cast<char *>(&group), size) ||
                      (group.header >> slots) != 1)) return false;
    int count = __builtin_popcount(group.header & (version - 1));
    if (size >= 0 && size != 1 + count * static_cast<int>(sizeof(Usage))) return false;
    const uint8_t bit = 1u << (number % slots);
    const int index = __builtin_popcount(group.header & (bit - 1));
    const bool present = group.header & bit;
    auto *entry = &group.entries[index];
    if (!write) {
      if (present) {
        if (entry->seconds < 0) return false;
        lifespan = entry->hours;
        turnOnSecondsCumulative = entry->seconds;
      }
    } else {
      if (lifespan == 10000 && !turnOnSecondsCumulative) {
        if (present) {
          memmove(entry, entry + 1, (count - index - 1) * sizeof(Usage));
          group.header &= ~bit;
          --count;
        }
      } else {
        if (!present) {
          memmove(entry + 1, entry, (count - index) * sizeof(Usage));
          group.header |= bit;
          ++count;
        }
        entry->hours = lifespan;
        entry->seconds = turnOnSecondsCumulative;
      }
      if (count) {
        if (!cfg->setBlob(key, reinterpret_cast<const char *>(&group), 1 + count * sizeof(Usage))) return false;
      } else if (size >= 0 && !cfg->eraseKey(key)) {
        return false;
      }
      cfg->saveWithDelay(5000);
    }
    savedSeconds = turnOnSecondsCumulative;
    lastSaveMs = millis();
    return true;
  }

  int32_t savedSeconds = 0;
  uint32_t lastSaveMs = 0;
};
#endif
