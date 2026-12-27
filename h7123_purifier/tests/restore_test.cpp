#ifdef TEST_H7122
#include "govee_h7122/govee_h7122.h"
#else
#include "govee_h7123/govee_h7123.h"
#endif
#include <cassert>
using namespace esphome;
template<class Parent> struct Device : Parent {using Parent::handle_;};
template<class D> void drain(D &d){for(int n=0;n<16;n++){test_now+=151;d.loop();}}
template<class D,class F> void check(bool h7123){
 D d;F f(&d);d.set_fan(&f);
 f.set_supported_preset_modes({"Low","Medium","High","Sleep","Auto"});
 fan::FanRestoreState saved;saved.state=false;saved.speed=2;
 f.test_restore=saved;d.setup();drain(d);assert(d.tx.empty());
 // A complete MCU report arrives after startup. Restore must use the snapshot,
 // even if live preferences/state have changed while waiting for the MCU.
 f.test_restore->state=true;
 uint8_t status[12]={1,1,1,0,0,0,0,0,1,0,100,0};
 d.handle_(0xF2,status,h7123?12:11);drain(d);
 assert(!d.tx.empty());assert(d.tx[0][2]==1 && d.tx[0][5]==0);
 assert(d.tx[1][2]==2 && d.tx[1][5]==6);
 if(h7123)assert(d.tx[2][2]==9 && d.tx[2][5]==2 && d.tx[2][6]==2);
 else assert(d.tx[2][2]==9 && d.tx[2][4]==1 && d.tx[2][5]==5);
 const auto count=d.tx.size();d.handle_(0xF2,status,h7123?12:11);drain(d);assert(d.tx.size()==count);
 // Restoring Auto must not be changed into a manual speed by native validation.
 d.tx.clear();saved.state=true;saved.speed=0;saved.preset_mode=4;
 f.test_restore=saved;f.setup_restore();d.handle_(0xF2,status,h7123?12:11);drain(d);
 const size_t mode_at=h7123?1:0;
 if(h7123)assert(d.tx[0][2]==1 && d.tx[0][5]==1);
 assert(d.tx[mode_at][2]==2 && d.tx[mode_at][5]==5);
 assert(d.tx.size()==mode_at+2 && d.tx[mode_at+1][2]==0xF1);
 // NO_RESTORE: native hook returns no restore state and the MCU is followed.
 d.tx.clear();f.test_restore.reset();f.setup_restore();drain(d);assert(d.tx.empty());
 // Native fallback ON with no saved speed/preset: zero speed clamps to level1.
 saved={};saved.state=true;f.test_restore=saved;f.setup_restore();d.handle_(0xF2,status,h7123?12:11);drain(d);
 if(h7123)assert(d.tx[0][2]==1 && d.tx[0][5]==1);
 assert(d.tx[mode_at][2]==2 && d.tx[mode_at][5]==6);
 if(h7123)assert(d.tx[2][2]==9 && d.tx[2][6]==1);
 else assert(d.tx[mode_at+1][2]==9 && d.tx[mode_at+1][5]==1);
 // A busy startup queue delays the restore rather than dropping its commands.
 d.tx.clear();d.handle_(0xF2,status,h7123?12:11);
 for(int i=0;i<10;i++)d.send(0xF0);
 saved.state=false;saved.speed=3;f.test_restore=saved;f.setup_restore();d.handle_(0xF2,status,h7123?12:11);drain(d);
 assert(d.tx.size()==14);
 for(int i=0;i<10;i++)assert(d.tx[i][2]==0xF0);
 assert(d.tx[10][2]==1 && d.tx[10][5]==0);
 // A user command received before readiness cancels the pending restore.
 d.tx.clear();saved.state=true;f.test_restore=saved;f.setup_restore();
 auto off=f.make_call();off.set_state(false);off.perform();drain(d);
 assert(d.tx.size()==2 && d.tx[0][2]==1 && d.tx[0][5]==0);
 const auto user_count=d.tx.size();d.handle_(0xF2,status,h7123?12:11);drain(d);
 assert(d.tx.size()==user_count);

}
int main(){
#ifdef TEST_H7122
 check<Device<govee_h7122::GoveeH7122>,govee_h7122::PurifierFan>(false);
#else
 check<Device<govee_h7123::GoveeH7123>,govee_h7123::PurifierFan>(true);
#endif
}
