#include "../motion_filter.h"
#include <cassert>
#include <iostream>
int main() {
    auto a=legacyAccel(0,0,100);
    assert(std::fabs(a.y+9.80665f)<.0001f);
    auto g=legacyGyro(0,0,1000);
    assert(g.y<-.87f && g.y>-.88f);
    auto slow=legacyGyro(5,3,0);
    GyroBias bias;
    Vec3 corrected{};
    for(int i=0;i<1200;i++) corrected=bias.update(slow,a,.0025f);
    assert(motionNorm(corrected)<.004f);
    auto turn=legacyGyro(1000,0,0);
    for(int i=0;i<400;i++) corrected=bias.update(turn,a,.0025f);
    assert(corrected.x>.86f);
    // Deck-count virtual reports must still be rotated into the Deck body frame.
    auto flat=goSBody({0.f,0.f,-9.80665f});
    auto upright=goSBody({0.f,-9.80665f,0.f});
    assert(flat.y>9.8f && flat.z==0.f);
    assert(upright.z<-9.8f && upright.y==0.f);
    // A recorded clockwise roll gives negative raw gyro Z and makes
    // raw gravity X more negative. The corrected gyro must predict that sign.
    const Vec3 screenRoll=goSNominalGyro({0,0,-1});
    assert(screenRoll.y<-.99f);
    const Vec3 rollDerivative=motionCross({0,0,-1},screenRoll);
    assert(rollDerivative.x<-.99f);
    // The sign correction must not affect the previously verified pitch axis.
    auto pitch=goSNominalGyro({1,0,0});
    assert(pitch.x==1 && pitch.y==0 && pitch.z==0);
    // In a tilted near-horizontal chair rotation the measured raw yaw
    // rate (Y positive, Z negative) must align with gravity's opposite.
    const auto up=goSBody({0,-.954f,-.30f});
    const auto yaw=goSNominalGyro({0,.954f,-.30f});
    assert(motionNorm(motionCross(up,yaw))<.001f);
    TiltRecovery recover;
    // Yaw around the gravity axis and pure translation do not trigger recovery.
    assert(recover.update({0,0,1},{0,0,1},.01f,.1f,.01f)==0.f);
    assert(recover.update({0,0,1},{0,0,0},.03f,.12f,.01f)==0.f);
    float weight=recover.update({0,0,1},{1,0,0},.01f,.04f,.01f);
    assert(weight>.99f && TiltRecovery::timeConstant(weight)<.36f);
    // After a tilt the correction remains briefly available, then fades away.
    weight=recover.update({0,1,0},{0,0,0},.01f,.09f,.01f);
    assert(weight>.95f);
    assert(recover.update({0,1,0},{0,0,0},.30f,.09f,.01f)==0.f);
    assert(recover.update({0,1,0},{0,0,0},.01f,.7f,.01f)==0.f);
    for (int i=0;i<160;++i) weight=recover.update({0,1,0},{0,0,0},.01f,.1f,.01f);
    assert(weight==0.f && TiltRecovery::timeConstant(weight)==3.f);
    auto noise=filterHorizontal({.04f,.025f,.3f});
    assert(noise.x==0 && noise.y==0 && noise.z==.3f);
    auto small=filterHorizontal({.1f,.02f,0});
    assert(small.x>0 && small.x<.1f);
    auto real=filterHorizontal({.5f,.4f,0});
    assert(real.x==.5f && real.y==.4f);
    assert(std::exp(-motionDrag(0)*1.5f)<.006f);
    assert(motionDrag(.5f)==1.f);
    GravityStartup startup;
    Vec3 direction{}; float magnitude=0.f;
    for(int i=0;i<200;i++) assert(!startup.update({0,-7.f,7.f},.3f,.004f,direction,magnitude));
    for(int i=0;i<80;i++) assert(!startup.update({0,-.2f,9.8f},.005f,.004f,direction,magnitude));
    bool ready=false;
    for(int i=0;i<20;i++) ready=startup.update({0,-.2f,9.8f},.005f,.004f,direction,magnitude)||ready;
    assert(ready && direction.z>.99f && magnitude>9.7f && magnitude<9.9f);
    GravityStartup interrupted;
    for(int i=0;i<75;i++) assert(!interrupted.update({0,-9.8f,0},0,.004f,direction,magnitude));
    assert(!interrupted.update({0,-7.f,7.f},0,.004f,direction,magnitude));
    for(int i=0;i<75;i++) assert(!interrupted.update({0,-7.f,7.f},0,.004f,direction,magnitude));
    LegacyHorizontalFilter coarse;
    // Alternate one- and two-count steps as seen while the Go S is held upright.
    for(int i=0;i<500;i++) {
        auto result=coarse.update({.015f,i%2 ? -.1f : -.196f,0.f},.016f);
        assert(result.x==0 && result.y==0);
    }
    Vec3 coarseMotion{};
    for(int i=0;i<20;i++) coarseMotion=coarse.update({.8f,0.f,0.0f},.016f);
    assert(coarseMotion.x>.65f);
    for(int i=0;i<120;i++) coarseMotion=coarse.update({0.f,-.12f,0.f},.016f);
    assert(coarseMotion.x==0 && coarseMotion.y==0);
    // Mild forward-only correction, symmetric for both yaw directions.
    assert(turnForwardAllowance({0,0,1},{0,0,.15f})==0.f);
    assert(turnForwardAllowance({0,0,1},{1,0,0})==0.f);
    const float allowance=turnForwardAllowance({0,0,1},{0,0,1});
    assert(allowance>.39f && allowance<.41f);
    assert(allowance==turnForwardAllowance({0,0,1},{0,0,-1}));
    assert(turnForwardAllowance({0,0,1},{0,0,3})<=.65f);
    LegacyHorizontalFilter base, correctedFilter;
    Vec3 b{}, c{};
    for(int i=0;i<100;i++) {
        b=base.update({.5f,1.4f,0.f},.016f);
        c=correctedFilter.update({.5f,1.4f,0.f},.016f,allowance);
    }
    assert(std::fabs(b.x-c.x)<.0001f);
    assert(c.y>.99f && c.y<1.01f); // large real forward signal remains
    for(int i=0;i<100;i++) c=correctedFilter.update({.5f,-1.f,0.f},.016f,allowance);
    assert(c.y<-.99f); // opposite sign unaffected
    correctedFilter.reset();
    for(int i=0;i<100;i++) c=correctedFilter.update({.5f,.3f,0.f},.016f,allowance);
    assert(c.y==0.f && c.x>.49f); // plausible inward component only
    correctedFilter.reset();
    for(int i=0;i<100;i++) c=correctedFilter.update({.5f,.3f,0.f},.016f,0.f);
    assert(c.y>.29f); // straight-line motion retained
    std::cout << "Motion filter tests passed\n";
}
