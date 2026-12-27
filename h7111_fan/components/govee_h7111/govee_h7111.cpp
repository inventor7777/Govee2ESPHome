#include "govee_h7111.h"
#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif
#include "esphome/core/log.h"
#include "esphome/core/alloc_helpers.h"
#include <cmath>
#include <cstring>
namespace esphome { namespace govee_h7111 {
static const char *const TAG="govee_h7111";
static uint8_t wire_mode(const std::string &preset) {
  if (preset=="Nature") return 2;
  if (preset=="Sleep") return 3;
  if (preset=="Turbo") return 4;
  if (preset=="Custom" || preset=="Auto") return 5;
  return 1;
}
bool GoveeH7111::send(uint8_t command,const uint8_t *data,size_t size) {
  if (tx_.push(command,data,size)) return true;
  ESP_LOGW(TAG,"Command %02X rejected: queue full/invalid payload",command); return false;
}
void GoveeH7111::query() {
  if (!can_send(3)) return;
  send(0xF1);
  if (firmware_ && !firmware_->has_state()) send_value(0xF7,1);
  if (hardware_ && !hardware_->has_state()) send_value(0xF7,2);
}
void GoveeH7111::setup() {
  fan_->setup_restore();
  auto restored_thresholds = auto_thresholds_;
  for (size_t i = 0; i < auto_temperatures_.size(); i++) {
    if (auto_temperatures_[i]) restored_thresholds[i] = auto_temperatures_[i]->load(restored_thresholds[i]);
  }
  if (restored_thresholds[0] < restored_thresholds[1]) auto_thresholds_ = restored_thresholds;
  publish_auto_thresholds_();
  if (auto_reflect_active_ && !std::isfinite(auto_reflect_temperature_)) auto_reflect_active_->publish_state(false);
  if (display_sleep_) display_sleep_->setup_restore();
  if (connected_) connected_->publish_state(false);
  set_timeout("initial",1000,[this]() { send_value(0xF0,heartbeat_++); query(); });
  set_interval("heartbeat",1000,[this]() { send_value(0xF0,heartbeat_++); });

  set_interval("auto",5000,[this]() { apply_auto_output_(); });
  set_interval("custom",1000,[this]() {
    if (!linked_ || !have_status_ || !custom_active_ || fan_->restore_pending() || !custom_output_) return;
    const int output=custom_output_(uint32_t(millis()-custom_since_)/1000);
    // Packed output matches stock: low nibble speed 1..8, bit 4 oscillation.
    if (output<0 || (output&~0x1F) || (output&15)<1 || (output&15)>8) return;
    if (output==custom_last_ || !can_send(3)) return;
    const uint8_t payload[]={5,uint8_t(output&15)};
    send(2,payload,2);
    const uint8_t flags=(status_[5]&~0x40) | ((output&0x10)?0x40:0);
    if ((custom_last_==0xFF) || ((custom_last_^output)&0x10)) send_value(3,flags);
    custom_last_=output; command_pending_(-1,5,output&15,(output&0x10)!=0);
  });
}
void GoveeH7111::update() { query(); }
void GoveeH7111::dump_config() {
  LOG_UPDATE_INTERVAL(this);
  ESP_LOGCONFIG(TAG,"Govee H7111: UART 9600 8N1; eight speeds, Nature/Sleep/Turbo/Custom/Auto");
}
void GoveeH7111::sync_network_status_() {
  if (!network_status_ || !(linked_)) return;
  bool visible = (auto_active_ || status_[0]) && !(status_[6] & 0x80);
#ifdef USE_WIFI
  if (wifi::global_wifi_component && wifi::global_wifi_component->is_disabled()) visible = false;
#endif
  const uint8_t mode = visible ? (network_status_->state ? 2 : 1) : 0;
  if (mode != network_status_sent_ && send(0xF3, &mode, 1)) {
    network_status_sent_ = mode;
  }
}
void GoveeH7111::loop() {
  // shortcut: retain delayed RX tails for 10s until LibreTiny UART RX is fixed.
  if (uint32_t(millis()-last_byte_)>10000) parser_.reset();
  uint8_t byte;
  for (size_t n=0;n<256 && available();n++) {
    if (!read_byte(&byte)) break;
    last_byte_=millis();
    parser_.feed(byte,[this](uint8_t c,const uint8_t *d,size_t s) { handle_(c,d,s); });
  }
  if (linked_ && uint32_t(millis()-last_status_)>=30000) {
    linked_=have_status_=false; custom_last_=0xFF; auto_last_=-1;
    auto_wait_mode_ = 0;
    if (connected_) connected_->publish_state(false);
    ESP_LOGW(TAG,"MCU full-status timeout");
  }
  if (pending_ && uint32_t(millis()-pending_since_)>=1500) {
    if (!retry_pending_()) {
      pending_=false;
      if (have_status_) publish_fan_();
    }
  }
  if (linked_ && have_status_ && !pending_ && can_send(5)) {
    fan_->restore_on_boot();
    if (!fan_->restore_pending() && display_sleep_) display_sleep_->restore_on_boot();
  }
  if (std::isfinite(auto_reflect_temperature_) && millis() - auto_reflect_updated_ >= 300000)
    clear_auto_reflect_temperature_();
  sync_network_status_();
  if (const auto *frame=tx_.ready(millis())) {
    if (frame->data[2]==0xF0) ESP_LOGV(TAG,"TX heartbeat");
    else ESP_LOGD(TAG,"TX %s",format_hex_pretty(frame->data.data(),frame->size).c_str());
    write_array(frame->data.data(),frame->size); tx_.sent(millis());
  }
}
bool GoveeH7111::retry_pending_() {
  const bool power=target_power_>=0 && status_[0]!=target_power_;
  const bool mode=target_mode_ && (status_[1]!=target_mode_ ||
      ((target_mode_==1 || target_mode_==5) && status_[2]!=target_speed_));
  const bool oscillation=target_oscillation_>=0 && bool(status_[5]&0x40)!=bool(target_oscillation_);
  if (!power && !mode && !oscillation) return false;
  if (retries_>=2) { ESP_LOGW(TAG,"Controller did not confirm fan request"); return false; }
  if (!can_send(4)) return true;
  if (power) send_value(1,target_power_);
  if (mode) {
    const uint8_t data[]={uint8_t(target_mode_),uint8_t(target_mode_==1 || target_mode_==5?target_speed_:0)};
    send(2,data,2);
  }
  if (oscillation) send_value(3,(status_[5]&~0x40) | (target_oscillation_?0x40:0));
  send(0xF1); ++retries_; pending_since_=millis(); return true;
}
void GoveeH7111::set_wifi_icon(uint8_t mode) {
  if (mode<=4) send_value(mode<3?0xF3:0xF4,mode<3?mode:mode-3);
}
void GoveeH7111::set_output(uint8_t mode,uint8_t speed) {
  if (mode<1 || mode>5 || speed<1 || speed>8 || !can_send(2)) return;
  custom_active_=auto_active_=false; retain_off_settings_=false; selected_preset_.clear();
  const uint8_t data[]={mode,uint8_t(mode==2 || mode==3 || mode==4?0:speed)};
  send(2,data,2); send(0xF1); command_pending_(-1,mode,speed,-1);
}
void GoveeH7111::set_auto_reflect_temperature(float temperature_c) {
  if (!(temperature_c >= -10.0f && temperature_c <= 45.0f)) {
    clear_auto_reflect_temperature_();
    return;
  }
  const bool was_active = std::isfinite(auto_reflect_temperature_);
  auto_reflect_updated_ = millis();
  auto_reflect_temperature_ = temperature_c;
  if (!was_active && auto_reflect_active_) auto_reflect_active_->publish_state(true);
}
void GoveeH7111::clear_auto_reflect_temperature_() {
  if (!std::isfinite(auto_reflect_temperature_)) return;
  auto_reflect_temperature_ = NAN;
  if (auto_reflect_active_) auto_reflect_active_->publish_state(false);
}
void GoveeH7111::publish_auto_thresholds_() {
  for (size_t i = 0; i < auto_temperatures_.size(); i++) {
    if (auto_temperatures_[i]) auto_temperatures_[i]->publish_state(auto_thresholds_[i]);
  }
}
bool GoveeH7111::set_auto_threshold(float temperature_c, bool full_speed) {
  auto candidate = auto_thresholds_;
  candidate[full_speed] = temperature_c;
  if (!(candidate[0] >= 10.0f && candidate[0] < candidate[1] && candidate[1] <= 40.0f)) {
    ESP_LOGW(TAG, "Auto start temperature must be below the full-speed temperature");
    return false;
  }
  auto_thresholds_ = candidate;
  return true;
}
void GoveeH7111::apply_auto_output_() {
  if (!auto_active_ || !std::isfinite(auto_reflect_temperature_) || !linked_ || !have_status_ ||
      pending_ || fan_->restore_pending() || !can_send(3)) return;

  const float temperature = auto_reflect_temperature_;
  const float start = auto_thresholds_[0];
  const float full_speed = auto_thresholds_[1];
  const float step = (full_speed - start) / 7.0f;
  constexpr float hysteresis = 0.5f;
  if (temperature < start - hysteresis) {
    auto_speed_ = 0;
  } else if (temperature >= full_speed) {
    auto_speed_ = 8;
  } else {
    if (auto_speed_ == 0 && temperature >= start) auto_speed_ = 1;
    while (auto_speed_ >= 1 && auto_speed_ < 7 && temperature >= start + auto_speed_ * step) ++auto_speed_;
    while (auto_speed_ > 1 && temperature < start + (auto_speed_ - 1) * step - hysteresis) --auto_speed_;
  }
  const int output = auto_speed_;
  if (output == auto_last_) return;
  auto_last_=output;
  const bool power=output!=0;
  const bool mode=power && (status_[1]!=5 || status_[2]!=output);
  if (mode) {
    const uint8_t data[]={5,uint8_t(output)};
    send(2,data,2);
  }
  if (bool(status_[0])!=power) send_value(1,power);
  if (mode || bool(status_[0])!=power) {
    send(0xF1);
    command_pending_(power,mode?5:0,output,-1);
  }
  // Auto remains selected while its requested output is idle.
  fan_->report(true,5,power?output:fan_->speed,(status_[5]&0x40)!=0);
}
void GoveeH7111::control_fan(const fan::FanCall &call) {
  if (call.get_oscillating().has_value() && !have_status_) {
    ESP_LOGW(TAG,"Oscillation requires initial MCU status"); return;
  }
  if (!can_send(5)) { ESP_LOGW(TAG,"Fan request rejected: queue full"); return; }
  const bool power=call.get_state().value_or(fan_->state);
  int expected_mode=0, expected_speed=0;
  std::string preset=selected_preset_;
  uint8_t speed=fan_->speed>=1 && fan_->speed<=8 ? fan_->speed : 1;
  if (call.has_preset_mode()) preset=call.get_preset_mode();
  if (call.get_speed().has_value()) { speed=*call.get_speed(); preset.clear(); }
  const bool changing_mode=call.has_preset_mode() || call.get_speed().has_value() ||
                           (call.get_state().has_value() && power);
  if (power && preset=="Auto") {
    const bool entering=!auto_active_ || changing_mode;
    auto_active_=true; custom_active_=false; retain_off_settings_=false;
    selected_preset_=preset;
    if (entering) {
      auto_last_ = -1;
      auto_wait_mode_ = have_status_ ? status_[1] : 0;
      pending_ = false;
    }
    const bool osc=call.get_oscillating().value_or(fan_->oscillating);
    if (call.get_oscillating().has_value()) {
      send_value(3,(status_[5]&~0x40) | (osc?0x40:0));
      send(0xF1); command_pending_(-1,0,0,osc);
    }
    fan_->report(true,5,speed,osc);
    if (entering) apply_auto_output_();
    return;
  }
  const bool leaving_auto=auto_active_;
  auto_active_=false;
  if ((call.get_state().has_value() || leaving_auto) && (!have_status_ || status_[0]!=power)) send_value(1,power);
  retain_off_settings_=!power;
  selected_preset_=preset;
  if (!power) custom_active_=false;
  if (power && changing_mode) {
    const uint8_t mode=wire_mode(preset);
    uint8_t initial_speed=speed;
    if (mode==5 && custom_output_) {
      custom_since_=millis(); custom_last_=0xFF;
      const int output=custom_output_(0);
      if (output>=0 && !(output&~0x1F) && (output&15)>=1 && (output&15)<=8) initial_speed=output&15;
    }
    const uint8_t data[]={mode,uint8_t(mode==2 || mode==3 || mode==4?0:initial_speed)};
    send(2,data,2); custom_active_=(mode==5);
    expected_mode=mode; expected_speed=initial_speed;
  }
  if (call.get_oscillating().has_value()) {
    const uint8_t flags=(status_[5]&~0x40) | (*call.get_oscillating()?0x40:0);
    send_value(3,flags);
  }
  // Publish accepted intent; controller reports settle after the captured stale ACK.
  const bool osc=call.get_oscillating().value_or(fan_->oscillating);
  fan_->report(power,wire_mode(preset),speed,osc);
  send(0xF1);
  command_pending_(call.get_state().has_value() || leaving_auto?int(power):-1,expected_mode,expected_speed,
                   call.get_oscillating().has_value()?int(*call.get_oscillating()):-1);
}
bool GoveeH7111::set_display_sleep(bool value) {
  if (!have_status_ || !can_send(2)) return false;
  // Bit 0x80 is feedback only; preserve other control bits without echoing it.
  send_value(7,(status_[6]&0x7D) | (value?2:0)); send(0xF1); return true;
}
void GoveeH7111::set_timer(uint16_t minutes) {
  if (minutes>1440 || !can_send(2)) return;
  const auto payload=encode_minutes(minutes); send(4,payload.data(),2); send(0xF1);
}
void GoveeH7111::publish_fan_() {
  if (!have_status_ || pending_ || fan_->restore_pending()) return;
  if (retain_off_settings_ && status_[0]==0) {
    fan_->report(false,wire_mode(selected_preset_),fan_->speed,(status_[5]&0x40)!=0);
    return;
  }
  retain_off_settings_=false;
  const uint8_t mode=status_[1];
  if (auto_active_) {
    const bool waiting_for_output = auto_last_ < 0;
    // While Auto waits, the MCU still reports the mode it had on entry.
    if (waiting_for_output && auto_wait_mode_ == 0) auto_wait_mode_ = mode;
    const bool keep_auto = waiting_for_output ? mode == auto_wait_mode_
        : (auto_last_ == 0 && status_[0] == 0) || (mode == 5 && status_[0] != 0);
    if (keep_auto) {
      fan_->report(true,5,status_[2],(status_[5]&0x40)!=0);
      return;
    }
    // A panel mode change or power-off while running relinquishes Auto ownership.
    auto_active_=false;
    if (waiting_for_output) selected_preset_.clear();
  }
  if (mode!=5) { custom_active_=false; selected_preset_.clear(); }
  else if (status_[0]==0) custom_active_=false;
  if (mode==2) selected_preset_="Nature";
  if (mode==3) selected_preset_="Sleep";
  if (mode==4) selected_preset_="Turbo";
  fan_->report(status_[0],mode,status_[2],(status_[5]&0x40)!=0);
}
void GoveeH7111::handle_(uint8_t command,const uint8_t *data,size_t size) {
  if (command==0xF0 && size==1) { ESP_LOGV(TAG,"RX heartbeat %u",data[0]); return; }
  ESP_LOGD(TAG,"RX %02X: %s",command,format_hex_pretty(data,size).c_str());
  if (command==0xF2 && size==8 && data[0]<=1 && data[1]>=1 && data[1]<=5 && data[2]<=8) {
    std::copy(data,data+8,status_.begin());
    if (!linked_ || millis() - last_status_ >= 30000) network_status_sent_ = 0xFF;
    have_status_=linked_=true; last_status_=millis();
    if (connected_) connected_->publish_state(true);
    if (motor_running_) motor_running_->publish_state(data[0]);
    if (display_visible_) display_visible_->publish_state((data[6]&0x80)==0);
    if (display_sleep_) display_sleep_->report(data[6]&2);
    const uint16_t minutes=(uint16_t(data[3])<<8)|data[4];
    if (timer_ && minutes<=1440) timer_->publish_state(minutes);
    publish_fan_();
  } else if (command==0xF1 && size==0) {
    if (have_status_ && uint32_t(millis()-last_status_)<30000) send(0xF2,status_.data(),8);
    else send(0xF1);
  } else if (command==0x01 && size==1 && data[0]<=1) {
    status_[0]=data[0]; if (motor_running_) motor_running_->publish_state(data[0]); publish_fan_();
  } else if (command==0x02 && size==2 && data[0]>=1 && data[0]<=5 && data[1]<=8) {
    status_[1]=data[0]; status_[2]=data[1]; publish_fan_();
  } else if (command==0x03 && size==1) {
    status_[5]=data[0]; publish_fan_();
  } else if (command==0x04 && size==2) {
    const uint16_t minutes=(uint16_t(data[0])<<8)|data[1];
    if (timer_ && minutes<=1440) timer_->publish_state(minutes);
    if (minutes<=1440) { status_[3]=data[0]; status_[4]=data[1]; }
  } else if (command==0x07 && size==1) {
    status_[6]=data[0];
    if (display_sleep_) display_sleep_->report(data[0]&2);
    if (display_visible_) display_visible_->publish_state((data[0]&0x80)==0);
  } else if (command==0xF7 && size==4) {
    if (data[0]==1 && firmware_) firmware_->publish_state(mcu_version_text(data,size));
    if (data[0]==2 && hardware_) hardware_->publish_state(mcu_version_text(data,size));
  } else if (controller_event_) {
    if (command==0xF4 && size==1) controller_event_->trigger("binding_started");
    if (command==0xF5 && size==1 && data[0]==1) controller_event_->trigger("test_started");
    if (command==0xF5 && size==1 && data[0]==2) controller_event_->trigger("test_advanced");
    if (command==0xF6 && size==0) controller_event_->trigger("factory_reset");
  }
}
void TowerFan::control(const fan::FanCall &call) {
  boot_state_.reset(); parent_->control_fan(call);
}
void TowerFan::report(bool power,uint8_t mode,uint8_t reported_speed,bool osc) {
  state=power; oscillating=osc;
  if (reported_speed>=1 && reported_speed<=8) speed=reported_speed;
  preset_=parent_->selected_preset_;
  if (mode==1) preset_.clear();
  if (mode==2) preset_="Nature";
  if (mode==3) preset_="Sleep";
  if (mode==4) preset_="Turbo";
  if (preset_.empty()) clear_preset_mode_(); else set_preset_mode_(preset_.c_str());
  publish_state();
}
void TowerFan::restore_on_boot() {
  if (!boot_state_) return;
  const auto saved=*boot_state_; boot_state_.reset();
  auto call=make_call(); call.set_state(saved.state); call.set_oscillating(saved.oscillating);
  const auto traits=get_traits(); const auto &presets=traits.supported_preset_modes();
  if (saved.preset_mode<presets.size()) call.set_preset_mode(presets[saved.preset_mode]);
  else call.set_speed(saved.speed>=1 && saved.speed<=8?saved.speed:1);
  call.perform();
}
void DisplaySleep::report(bool value) {
  reported_=value; if (!boot_state_) publish_state(value);
}
void DisplaySleep::restore_on_boot() {
  if (!boot_state_ || !reported_) return;
  const bool value=*boot_state_;
  if (value!=*reported_ && !parent_->set_display_sleep(value)) return;
  boot_state_.reset(); if (value==*reported_) publish_state(value);
}
void DisplaySleep::write_state(bool value) {
  boot_state_.reset(); parent_->set_display_sleep(value);
}
float AutoTemperature::load(float fallback) {
  preference_ = make_entity_preference<uint8_t>();
  uint8_t stored;
  if (preference_.load(&stored) && stored >= 20 && stored <= 80) return stored / 2.0f;
  return fallback;
}
void AutoTemperature::control(float value) {
  if (!(value >= 10.0f && value <= 40.0f)) return;
  const auto stored = static_cast<uint8_t>(std::lround(value * 2.0f));
  const float temperature = stored / 2.0f;
  if (!parent_->set_auto_threshold(temperature, full_speed_)) return;
  preference_.save(&stored);
  publish_state(temperature);
}
void ShutdownTimer::control(float value) {
  if (std::isfinite(value) && value>=0 && value<=1440 && value==std::floor(value)) parent_->set_timer(value);
}
} }
