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
    std::cout << "Motion filter tests passed\n";
}
