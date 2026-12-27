#include "govee_h7126.h"
#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif
#include "esphome/core/log.h"
#include "esphome/core/alloc_helpers.h"
#include <cmath>
#include <cstring>

namespace esphome { namespace govee_h7126 {
static const char *const TAG="govee_h7126";
void GoveeH7126::set_wifi_icon(uint8_t mode) {
  if (mode > 4) return;
  const uint8_t command = mode < 3 ? 0xF3 : 0xF4;
  const uint8_t value = mode < 3 ? mode : mode - 3;
  if (!queue_.push(command, &value, 1))
    ESP_LOGW(TAG, "Wi-Fi icon command rejected: queue full");
}
void GoveeH7126::setup() {
 fan_->setup_restore();
 if(display_sleep_)display_sleep_->setup_restore();
 if(connected_)connected_->publish_state(false);
 set_timeout("initial_query",1000,[this](){send_value(0xF0,heartbeat_++);send_value(0xF1,1);send_value(0x11,1);});
 set_interval("heartbeat",1000,[this](){send_value(0xF0,heartbeat_++);});

 auto versions=[this](){
  if(firmware_&&!firmware_->has_state())send_value(0xF7,1);
  if(hardware_&&!hardware_->has_state())send_value(0xF7,2);
 };
 set_timeout("initial_versions",2000,versions);
 set_interval("versions",60000,versions);
 set_interval("filter",60000,[this](){if(filter_life_)send_value(0x11,1);});
}
void GoveeH7126::update() { send_value(0xF1,1); }
void GoveeH7126::dump_config() {
  LOG_UPDATE_INTERVAL(this);
 ESP_LOGCONFIG(TAG,"Govee H7126: 19200 8N1, short UART frames; experimental");
 ESP_LOGCONFIG(TAG,"Modes: Sleep, Low, High; stock Wi-Fi-side Custom schedule is not implemented");
}
bool GoveeH7126::send(uint8_t command,const uint8_t *data,size_t size) {
 if(queue_.push(command,data,size))return true;
 ESP_LOGW(TAG,"TX %02X rejected: invalid payload or queue full",command);return false;
}
void GoveeH7126::sync_network_status_() {
  if (!network_status_ || !(have_status_)) return;
  bool visible = (status_[1] & 0x40) && (!(status_[1] & 0x20) || (status_[1] & 0x10));
#ifdef USE_WIFI
  if (wifi::global_wifi_component && wifi::global_wifi_component->is_disabled()) visible = false;
#endif
  const uint8_t mode = visible ? (network_status_->state ? 2 : 1) : 0;
  if (mode != network_status_sent_ && queue_.push(0xF3, &mode, 1)) {
    network_status_sent_ = mode;
  }
}
void GoveeH7126::loop() {
 const uint32_t idle=millis()-last_byte_;
 // shortcut: retain delayed RX tails for 10s until LibreTiny issue #419 is fixed.
 if(idle>10000)parser_.reset();
 uint8_t byte;
 for(size_t n=0;n<256&&available();n++) {
  if(!read_byte(&byte))break;
  last_byte_=millis();
  parser_.feed(byte,[this](uint8_t command,const uint8_t *data,size_t size){handle_(command,data,size);});
 }
 if(have_status_&&uint32_t(millis()-last_status_)>=30000) {
  have_status_=false;
  if(connected_)connected_->publish_state(false);
  ESP_LOGW(TAG,"MCU full-status timeout");
 }
 if(have_status_) {
  if(queue_.free_slots()>=3)fan_->restore_on_boot();
  if(!fan_->restore_pending()&&display_sleep_)display_sleep_->restore_on_boot();
 }
 sync_network_status_();
 if(const auto *frame=queue_.ready(millis())) {
  if(frame->data[1]==0xF0)ESP_LOGV(TAG,"TX heartbeat");
  else ESP_LOGD(TAG,"TX %s",format_hex_pretty(frame->data.data(),frame->size).c_str());
  write_array(frame->data.data(),frame->size);queue_.sent(millis());
 }
}
void GoveeH7126::report_status_() {
 fan_->state=(status_[1]&0x40)!=0;
 fan_->report_mode(status_[0]>>4);
 fan_->publish_state();
 if(display_sleep_)display_sleep_->report_state((status_[1]&0x20)!=0);
 if(display_temporarily_awake_)display_temporarily_awake_->publish_state((status_[1]&0x10)!=0);
 if(filter_expired_)filter_expired_->publish_state((status_[1]&1)!=0);
 if(filter_warning_)filter_warning_->publish_state((status_[1]&2)!=0);
 if(motor_fault_)motor_fault_->publish_state((status_[1]&4)!=0);
 if(panel_interaction_&&(status_[1]&0x80))panel_interaction_->trigger("interaction");
}
void GoveeH7126::handle_(uint8_t command,const uint8_t *data,size_t size) {
 if(command==0xF0){ESP_LOGV(TAG,"RX heartbeat");return;}
 ESP_LOGD(TAG,"RX cmd=%02X len=%u data=%s",command,unsigned(size),format_hex_pretty(data,size).c_str());
 if(command==0xF2&&size==2) {
  const uint8_t mode=data[0]>>4;
  if(mode>4||(mode==0&&(data[1]&0x40))) {ESP_LOGW(TAG,"Invalid status mode");return;}
  if (!have_status_ || millis() - last_status_ >= 30000) network_status_sent_ = 0xFF;
  status_[0]=data[0];status_[1]=data[1];have_status_=true;last_status_=millis();
  if(connected_)connected_->publish_state(true);
  report_status_();
 } else if(command==0xF1&&size==1) {
  if(have_status_&&uint32_t(millis()-last_status_)<30000)send(0xF2,status_.data(),status_.size());
 } else if(command==0x01&&size==1&&data[0]<=1) {
  status_[1]=(status_[1]&~0x40)|(data[0]?0x40:0);
  fan_->state=data[0];fan_->publish_state();
 } else if(command==0x02&&size==1&&(data[0]>>4)>=1&&(data[0]>>4)<=4) {
  status_[0]=data[0];
  fan_->report_mode(data[0]>>4);
  fan_->publish_state();
 } else if(command==0x07&&size==1&&data[0]<=1) {
  status_[1]=(status_[1]&~0x20)|(data[0]?0x20:0);
  if(display_sleep_)display_sleep_->report_state(data[0]);
 } else if(command==0x04&&size==2) {
  const uint16_t minutes=(uint16_t(data[0])<<8)|data[1];
  if(shutdown_timer_&&minutes<=1440)shutdown_timer_->publish_state(minutes);
 } else if(command==0x11&&size==1&&data[0]<=100) {
  if(filter_life_)filter_life_->publish_state(data[0]);
 } else if(command==0xF7&&size==2) {
  if((data[0]&0x80)&&firmware_)firmware_->publish_state(version_text(data));
  else if((data[0]&0x40)&&hardware_)hardware_->publish_state(version_text(data));
 }
}
static const char *const PRESETS[]={"Sleep","Low","High"};
void PurifierFan::report_mode(uint8_t mode) {
 if(mode>=1&&mode<=3){speed=mode;set_preset_mode_(PRESETS[mode-1]);}
 else {speed=0;clear_preset_mode_();} // Custom schedule has no fixed manual speed.
}
void PurifierFan::restore_on_boot() {
 if(!boot_state_)return;
 const auto saved=*boot_state_;boot_state_.reset();
 auto call=make_call();call.set_state(saved.state);
 const auto traits=get_traits();
 const auto &presets=traits.supported_preset_modes();
 if(saved.preset_mode<presets.size())call.set_preset_mode(presets[saved.preset_mode]);
 else if(saved.speed>=1&&saved.speed<=3)call.set_speed(saved.speed);
 else if(saved.state)call.set_speed(1);
 call.perform();
}
void PurifierFan::control(const fan::FanCall &call) {
 boot_state_.reset();
 const bool power=call.get_state().has_value();
 int selected=call.get_speed().value_or(0);
 const bool preset=call.has_preset_mode()&&call.get_preset_mode()[0]!='\0';
 if(preset){
  selected=0;
  for(int i=0;i<3;i++)if(std::strcmp(call.get_preset_mode(),PRESETS[i])==0)selected=i+1;
 }
 const bool speed=call.get_speed().has_value()||preset;
 if(!power&&!speed)return;
 if(speed&&(selected<1||selected>3))return;
 if(!parent_->can_send(1+power+speed)){ESP_LOGW(TAG,"Fan command rejected: queue full");return;}
 if(speed)parent_->send_value(0x02,(uint8_t(selected)<<4)|6);
 if(power)parent_->send_value(0x01,*call.get_state());
 parent_->send_value(0xF1,1);
}
void DisplaySleep::report_state(bool state) {
 reported_state_=state;
 if(!boot_state_)publish_state(state);
}
void DisplaySleep::restore_on_boot() {
 if(!boot_state_||!reported_state_)return;
 const bool desired=*boot_state_;
 if(desired!=*reported_state_&&!parent_->can_send(2))return;
 boot_state_.reset();
 if(desired!=*reported_state_)write_state(desired);
 else publish_state(desired);
}
void DisplaySleep::write_state(bool state) {
 boot_state_.reset();
 if(!parent_->can_send(2))return;
 parent_->send_value(0x07,state);parent_->send_value(0xF1,1);
}
void ShutdownTimer::control(float minutes) {
 if(!std::isfinite(minutes)||minutes<0||minutes>1440||minutes!=std::floor(minutes))return;
 const uint16_t value=minutes;const uint8_t data[]={uint8_t(value>>8),uint8_t(value)};
 parent_->send(0x04,data,2);
}
void GoveeH7126::reset_filter_life() {
 if(!can_send(2))return;
 send_value(0x13,0);send_value(0x11,1);
}
} }
