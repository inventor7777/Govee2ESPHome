#pragma once
#include "govee_h7123.h"
#include "esphome/core/automation.h"

namespace esphome { namespace govee_h7123 {
template<typename... Ts> class WifiIconAction : public Action<Ts...> {
 public:
  explicit WifiIconAction(GoveeH7123 *parent) : parent_(parent) {}
  TEMPLATABLE_VALUE(uint8_t, mode)
  void play(const Ts &...x) override { parent_->set_wifi_icon(this->mode_.value(x...)); }
 protected:
  GoveeH7123 *parent_;
};
template<typename... Ts> class ResetFilterLifeAction : public Action<Ts...> {
 public:
  explicit ResetFilterLifeAction(GoveeH7123 *parent) : parent_(parent) {}
  void play(const Ts &...x) override { parent_->reset_filter_life(); }
 protected:
  GoveeH7123 *parent_;
};
} }
