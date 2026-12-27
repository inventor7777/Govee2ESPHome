#pragma once
#include "govee_h7122.h"
#include "esphome/core/automation.h"

namespace esphome { namespace govee_h7122 {
template<typename... Ts> class WifiIconAction : public Action<Ts...> {
 public:
  explicit WifiIconAction(GoveeH7122 *parent) : parent_(parent) {}
  TEMPLATABLE_VALUE(uint8_t, mode)
  void play(const Ts &...x) override { parent_->set_wifi_icon(this->mode_.value(x...)); }
 protected:
  GoveeH7122 *parent_;
};
template<typename... Ts> class TimerAction : public Action<Ts...> {
 public:
  TimerAction(GoveeH7122 *parent, bool enabled) : parent_(parent), enabled_(enabled) {}
  void play(const Ts &...x) override { parent_->send_timer_command(enabled_); }
 protected:
  GoveeH7122 *parent_;
  const bool enabled_;
};
template<typename... Ts> class ResetFilterLifeAction : public Action<Ts...> {
 public:
  explicit ResetFilterLifeAction(GoveeH7122 *parent) : parent_(parent) {}
  void play(const Ts &...x) override { parent_->reset_filter_life(); }
 protected:
  GoveeH7122 *parent_;
};
} }
