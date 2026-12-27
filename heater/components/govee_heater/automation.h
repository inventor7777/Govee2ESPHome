#pragma once
#include "govee_heater.h"
#include "esphome/core/automation.h"

namespace esphome { namespace govee_heater {
template<typename... Ts> class WifiIconAction : public Action<Ts...> {
 public:
  explicit WifiIconAction(GoveeHeater *parent) : parent_(parent) {}
  TEMPLATABLE_VALUE(uint8_t, mode)
  void play(const Ts &...x) override { parent_->set_wifi_icon(this->mode_.value(x...)); }
 protected:
  GoveeHeater *parent_;
};

template<typename... Ts> class AutoReflectAction : public Action<Ts...> {
 public:
  explicit AutoReflectAction(GoveeHeater *parent) : parent_(parent) {}
  TEMPLATABLE_VALUE(float, temperature_c)
  void play(const Ts &...x) override { parent_->set_auto_reflect_temperature(this->temperature_c_.value(x...)); }
 protected:
  GoveeHeater *parent_;
};
} }
