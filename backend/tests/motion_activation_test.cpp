#include "../motion_activation.h"
#include <cassert>
#include <iostream>

int main() {
    MotionActivation manual(false,false);
    assert(manual.update(.016,true,0,0,0,0));
    assert(!manual.update(.016,false,0,0,0,0));

    MotionActivation idle(true,false);
    for (int i=0;i<300;i++) assert(!idle.update(.02,true,.02,0,.01,0));
    assert(idle.update(.02,true,.6,0,0,0));
    for (int i=0;i<300;i++) assert(idle.update(.02,true,.03,0,.01,12)); // finish glide
    assert(idle.update(.02,true,.03,0,.01,0));
    for (int i=0;i<160;i++) idle.update(.02,true,.03,0,.01,0);
    assert(!idle.update(.02,true,.03,0,.01,0));
    for (int i=0;i<5;i++) assert(!idle.update(.02,true,.25,0,0,0));
    for (int i=0;i<3;i++) idle.update(.02,true,.25,0,0,0);
    assert(idle.update(.02,true,.25,0,0,0));
    assert(!idle.update(.02,false,0,0,0,0));

    MotionActivation vehicle(false,true);
    for (int i=0;i<300;i++) assert(!vehicle.update(.02,true,.9,.1,1.1,0)); // hand rotation
    for (int i=0;i<300;i++) assert(!vehicle.update(.02,true,.9,1.8,.1,0)); // impact/steps
    for (int i=0;i<50;i++) assert(!vehicle.update(.02,true,.6,.1,.02,0));
    for (int i=0;i<50;i++) vehicle.update(.02,true,.6,.1,.02,0);
    assert(vehicle.vehicleLikely());
    assert(vehicle.update(.02,true,.01,0,0,0)); // hold at traffic stop
    for (int i=0;i<3200;i++) vehicle.update(.02,true,.01,0,0,0);
    assert(!vehicle.vehicleLikely());
    assert(!vehicle.update(.02,false,0,0,0,0));

    MotionActivation combined(true,true);
    for (int i=0;i<100;i++) combined.update(.02,true,1,.05,.02,30);
    assert(combined.update(.02,true,1,.05,.02,30));
    for (int i=0;i<200;i++) combined.update(.02,true,0,0,0,0);
    assert(combined.vehicleLikely());
    assert(!combined.update(.02,true,0,0,0,0));
    assert(combined.update(.02,true,.6,0,0,0));
    std::cout << "Motion activation tests passed\n";
}
