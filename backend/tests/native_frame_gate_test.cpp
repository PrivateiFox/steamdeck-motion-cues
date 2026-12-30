#include "../native_frame_gate.h"
#include <cassert>
int main() {
    NativeFrameGate gate(30);
    assert(gate.shouldRender(0,0,0,100,0,0));
    gate.presented(0,0,0,0);
    assert(!gate.shouldRender(.02,3,0,100,0,100));
    assert(gate.shouldRender(.034,3,0,100,0,100));
    assert(!gate.shouldRender(.034,1,0,100,0,10));
    assert(gate.shouldRender(.067,1,0,100,0,10));
    assert(!gate.shouldRender(1,0,0,100,0,0));
    assert(!gate.shouldRender(1,200.1,0,100,0,0));
    assert(gate.shouldRender(1,199,0,100,0,0));
    assert(gate.shouldRender(1,0,0,100,.01f,0));
    gate.reset();
    assert(gate.shouldRender(0,0,0,100,0,0));
    NativeFrameGate saver(15);
    saver.presented(0,0,0,0);
    assert(!saver.shouldRender(.034,10,0,100,0,300));
    assert(saver.shouldRender(.067,20,0,100,0,300));
}
