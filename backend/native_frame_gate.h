#pragma once
#include <cmath>

// Rendering cadence is independent of the IMU/physics cadence. Only wake the
// compositor when a visible change is due, with the chosen rate as a ceiling.
class NativeFrameGate {
public:
    explicit NativeFrameGate(int maxHz) : maxHz_(maxHz) {}
    void reset() { valid_ = false; }
    bool shouldRender(double now, double x, double y, double spacing,
                      float phase, float speed) const {
        if (!valid_) return true;
        // Slow movement needs fewer presents; at 15 Hz, 45 px/s moves at most 3 px.
        const int hz = speed <= 45.f && maxHz_ > 15 ? 15 : maxHz_;
        // The steady-clock loop is nominally 60 Hz: small scheduling jitter
        // should not accidentally halve the requested frame rate.
        if (now - lastTime_ < 1.0 / hz - 0.001) return false;
        const double period = 2.0 * spacing;
        const double dx = std::remainder(x - lastX_, period);
        const double dy = std::remainder(y - lastY_, period);
        return std::hypot(dx, dy) >= 0.35 || std::abs(phase - lastPhase_) >= 0.005f;
    }
    void presented(double now, double x, double y, float phase) {
        valid_ = true;
        lastTime_ = now; lastX_ = x; lastY_ = y; lastPhase_ = phase;
    }
private:
    int maxHz_;
    bool valid_ = false;
    double lastTime_ = 0, lastX_ = 0, lastY_ = 0;
    float lastPhase_ = 0;
};
