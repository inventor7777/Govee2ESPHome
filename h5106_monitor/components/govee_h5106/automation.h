#pragma once
#include "govee_h5106.h"
#include "esphome/core/automation.h"

namespace esphome { namespace govee_h5106 {
template<typename... Ts> class WifiIconAction : public Action<Ts...> {
 public:
  explicit WifiIconAction(GoveeH5106 *parent) : parent_(parent) {}
  TEMPLATABLE_VALUE(uint8_t, mode)
  void play(const Ts &...x) override { parent_->set_wifi_icon(this->mode_.value(x...)); }
 protected:
  GoveeH5106 *parent_;
};
template<typename... Ts> class DisplaySettingAction : public Action<Ts...> {
 public:
  DisplaySettingAction(GoveeH5106 *parent, uint8_t command) : parent_(parent), command_(command) {}
  TEMPLATABLE_VALUE(uint8_t, value)
  void play(const Ts &...x) override { parent_->set_display_setting(command_, this->value_.value(x...)); }
 protected:
  GoveeH5106 *parent_;
  const uint8_t command_;
};
} }
