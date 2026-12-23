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
    std::cout << "Motion filter tests passed\n";
}
