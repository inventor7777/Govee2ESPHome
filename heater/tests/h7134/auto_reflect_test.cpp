#include "model_adapter.h"
#include <cassert>
#include <cmath>
using namespace esphome;
using namespace esphome::govee_heater;
using namespace esphome::climate;
class Heater : public GoveeHeater { public:
 void ready(Model model) {
   set_model(model); have_status_=true; last_status_=test_now;
   status_[0]=1; status_[1]=model_->auto_mode;
   status_[model_->temperature]=0x1C; status_[model_->temperature+1]=0x20; // 72 F
 }
 bool allowed() { return allowed_(); }
 void fault() { status_[model_->temperature]=0xFF;status_[model_->temperature+1]=0xFF; }
 uint8_t high_output() { return 3+model_->heat_offset; }
 void drain() { for (int i=0;i<15;++i) { test_now+=100;loop(); } }

};
class Engine : public Climate { void control(const ClimateCall &) override {} };
int main() {
 for (auto model : {Model::H7131,Model::H7134}) {
  test_now=100; Heater h;h.ready(model);
  assert(std::fabs(h.control_temperature()-celsius(7200))<0.01);
  h.set_auto_reflect_temperature(18);
  assert(h.control_temperature()==18 && h.allowed());
  Engine engine;TestHeaterClimate ui(&h);ui.set_thermostat(&engine);h.set_climate(&ui);
  engine.mode=CLIMATE_MODE_HEAT_COOL;engine.action=CLIMATE_ACTION_HEATING;engine.target_temperature_low=24;
  ui.make_call().set_mode(CLIMATE_MODE_HEAT_COOL).perform();assert(ui.current_temperature==18 && !h.stop_requested());
  h.drain();bool high=false;
  for (const auto &frame : h.tx) if(frame[2]==9 && frame[5]==h.high_output()) high=true;
  assert(high); // The external 6 C gap, not the smaller onboard gap, selects High.

  for (float invalid : {NAN, INFINITY, -INFINITY, -11.0f, 46.0f}) {
   h.set_auto_reflect_temperature(18);
   h.set_auto_reflect_temperature(invalid);
   assert(std::fabs(h.control_temperature()-celsius(7200))<0.01);
  }
  h.clear_auto_reflect_temperature();
  engine.publish_state();
  assert(std::fabs(ui.current_temperature-celsius(7200))<0.01);
  assert(!h.stop_requested() && h.allowed());
  h.set_auto_reflect_temperature(20);engine.publish_state();
  assert(ui.current_temperature==20 && !h.stop_requested());
  h.fault();engine.publish_state();assert(h.stop_requested() && !h.allowed());
 }
 for (auto model : {Model::H7131,Model::H7134}) {
  test_now=100;
  Heater heater;
  heater.ready(model);
  heater.set_auto_reflect_temperature(25.56f);
  heater.drain();
  if (model == Model::H7131) {
   assert(heater.tx.empty());
   continue;
  }
  assert(heater.tx.size() == 1);
  assert((heater.tx.back() == std::vector<uint8_t>{0x55, 0x10, 0x17, 0, 3, 1, 0x1E, 0x78, 0x16}));

  heater.set_auto_reflect_temperature(25.60f); // Same rounded Fahrenheit reading.
  heater.drain();
  assert(heater.tx.size() == 1);

  heater.set_auto_reflect_temperature(26.67f); // Superseded before the UART loop.
  heater.clear_auto_reflect_temperature();
  heater.drain();
  assert(heater.tx.size() == 2);
  assert((heater.tx.back() == std::vector<uint8_t>{0x55, 0x10, 0x17, 0, 3, 0, 0, 0, 0x7F}));
 }

 for (auto model : {Model::H7131, Model::H7134}) {
  test_now = UINT32_MAX - 1000;
  Heater heater;
  sensor::Sensor control;
  binary_sensor::BinarySensor active;
  heater.set_control_temperature(&control);
  heater.set_auto_reflect_active(&active);
  heater.ready(model);
  heater.setup();
  assert(active.history.size() == 1 && !active.state);
  heater.set_auto_reflect_temperature(20);
  assert(control.state == 20);
  test_now += 120000;
  heater.set_auto_reflect_temperature(20); // An unchanged heartbeat renews the timeout.
  test_now += 299999;
  heater.ready(model);
  heater.loop();
  assert(control.state == 20 && active.state);
  ++test_now;
  heater.loop();
  assert(std::fabs(control.state - celsius(7200)) < 0.01 && !active.state);
  heater.set_auto_reflect_temperature(21);
  assert(control.state == 21 && active.state);
  heater.set_auto_reflect_temperature(46);
  assert(std::fabs(control.state - celsius(7200)) < 0.01 && !active.state);
  heater.set_auto_reflect_temperature(22);
  heater.clear_auto_reflect_temperature();
  assert(std::fabs(control.state - celsius(7200)) < 0.01 && !active.state);
 }

}
