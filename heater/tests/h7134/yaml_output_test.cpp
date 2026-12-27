#include "govee_heater/govee_heater.h"
#include "yaml_policy_fixture.h"
#include <cassert>
using namespace esphome;
using namespace esphome::govee_heater;
using namespace esphome::climate;
class Device : public GoveeHeater {
 public:
  void ready(Model model) {
    set_model(model); have_status_=true; last_status_=test_now;
    status_[0]=1; status_[1]=model_->auto_mode;
    status_[model_->temperature]=0x1C; status_[model_->temperature+1]=0x20;
  }
  void drain() { for(int i=0;i<12;++i) { test_now+=150;loop(); } }
};
class Engine : public Climate { void control(const ClimateCall &) override {} };

void test_stage_delay(Model model) {
  // Start near the end of the millis() range and verify a stage change after wrap.
  const uint32_t start = UINT32_MAX - 10000;
  test_now = start;
  Device d;
  Engine engine;
  HeaterClimate ui(&d);
  ui.set_thermostat(&engine);
  d.set_climate(&ui);
  d.setup();
  d.ready(model);
  engine.mode = CLIMATE_MODE_HEAT_COOL;
  engine.action = CLIMATE_ACTION_HEATING;
  engine.target_temperature_low = 25;
  engine.target_temperature_high = 28;
  int requested = 1;
  ui.set_auto_mode_output([&](bool, float, float) { return requested; });
  const auto &reevaluate = d.test_intervals.at("auto_output");
  const auto heat_offset = model_config(model).heat_offset;
  ui.make_call().set_mode(CLIMATE_MODE_HEAT_COOL).perform();
  assert(ui.auto_heat_level() == 1);
  d.drain();
  assert(d.tx.back()[2] == 9 && d.tx.back()[5] == 1 + heat_offset);

  d.tx.clear();
  requested = 3;
  test_now = start + 29999;
  d.ready(model);
  reevaluate();
  assert(ui.auto_heat_level() == 1);
  d.loop();
  assert(d.tx.empty());

  // The interval reads the latest request without a new thermostat state.
  requested = 2;
  ++test_now;
  reevaluate();
  assert(ui.auto_heat_level() == 2);
  d.drain();
  assert(d.tx.back()[2] == 9 && d.tx.back()[5] == 2 + heat_offset);

  // The thermostat can switch to blower and back to heat within the hold time.
  engine.action = CLIMATE_ACTION_COOLING;
  engine.publish_state();
  assert(ui.auto_heat_level() == 0);
  d.drain();
  assert(d.tx.back()[2] == 9 && d.tx.back()[5] == model_config(model).auto_fan_output);
  requested = 3;
  engine.action = CLIMATE_ACTION_HEATING;
  engine.publish_state();
  assert(ui.auto_heat_level() == 3);
  d.drain();
  assert(d.tx.back()[2] == 9 && d.tx.back()[5] == 3 + heat_offset);

  requested = 0;
  reevaluate();
  assert(ui.auto_heat_level() == 0 && d.stop_requested());
}

int main() {
  for(auto model : {Model::H7131,Model::H7134}) {
    test_stage_delay(model);
    for(int requested : {-1,0,1,2,3,4,257}) {
      test_now=100;Device d;d.ready(model);Engine engine;HeaterClimate ui(&d);
      ui.set_thermostat(&engine);d.set_climate(&ui);
      engine.mode=CLIMATE_MODE_HEAT_COOL;engine.action=CLIMATE_ACTION_HEATING;engine.target_temperature_low=25;engine.target_temperature_high=28;
      ui.set_auto_mode_output([requested](bool, float target, float current) {
        assert(target==25 && current==celsius(7200));return requested;
      });
      ui.make_call().set_mode(CLIMATE_MODE_HEAT_COOL).perform();d.drain();
      const bool valid=requested>=1 && requested<=3;
      assert(d.stop_requested()!=valid);
      bool saw_output=false;
      for(const auto &frame:d.tx) {
        if(frame[2]==9 && frame[5]) {
          assert(valid && frame[5]==requested+model_config(model).heat_offset);
          saw_output=true;
        }
      }
      assert(saw_output==valid);
    }
    // An absent policy cannot accidentally start heating.
    test_now=100;Device d;d.ready(model);Engine engine;HeaterClimate ui(&d);
    ui.set_thermostat(&engine);d.set_climate(&ui);
    engine.mode=CLIMATE_MODE_HEAT_COOL;engine.action=CLIMATE_ACTION_HEATING;engine.target_temperature_low=25;engine.target_temperature_high=28;
    ui.make_call().set_mode(CLIMATE_MODE_HEAT_COOL).perform();assert(d.stop_requested());
  }
}
