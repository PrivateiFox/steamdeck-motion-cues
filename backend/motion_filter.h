#pragma once
#include <algorithm>
#include <cmath>

struct Vec3 {
    float x = 0.f, y = 0.f, z = 0.f;
};

inline float motionNorm(Vec3 v) { return std::sqrt(v.x*v.x + v.y*v.y + v.z*v.z); }
inline Vec3 motionSub(Vec3 a, Vec3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }

// Legacy InputPlumber Go S centi-g and 0.05 degrees/s. Both sensors
// must be rotated into the same right-handed frame, including screen-normal.
inline Vec3 legacyAccel(float x, float y, float z) {
    constexpr float scale = .0980665f;
    return {x*scale,-z*scale,y*scale};
}
inline Vec3 legacyGyro(float x, float y, float z) {
    constexpr float scale = .05f * 3.14159265358979323846f / 180.f;
    return {x*scale,-z*scale,y*scale};
}

// Learn a small zero-rate bias only across a stable gravity-direction window.
// Bound it tightly so sustained actual turns cannot be calibrated away.
class GyroBias {
public:
    Vec3 update(Vec3 angularRate, Vec3 acceleration, float dt) {
        const float mag = motionNorm(acceleration);
        if (mag < 9.f || mag > 10.7f || motionNorm(angularRate) > .025f) {
            quiet_ = 0.f;
        } else {
            Vec3 direction{acceleration.x/mag,acceleration.y/mag,acceleration.z/mag};
            if (quiet_ == 0.f || motionNorm(motionSub(direction,anchor_)) > .006f) {
                anchor_=direction; quiet_=0.f;
            }
            quiet_ += dt;
            if (quiet_ > .40f) {
                const float gain = -std::expm1(-dt / .8f);
                auto learn=[gain](float old,float raw) {return std::clamp(old+gain*(raw-old),-.008f,.008f);};
                bias_={learn(bias_.x,angularRate.x),learn(bias_.y,angularRate.y),learn(bias_.z,angularRate.z)};
            }
        }
        Vec3 corrected=motionSub(angularRate,bias_);
        auto deadzone=[](float v){return std::fabs(v)<.004f ? 0.f : v;};
        return {deadzone(corrected.x),deadzone(corrected.y),deadzone(corrected.z)};
    }
private:
    Vec3 bias_{},anchor_{};
    float quiet_=0.f;
};

// Very small horizontal residuals are below the useful visual-motion threshold.
// Taper smoothly rather than clipping signs or changing the direction.
inline Vec3 filterHorizontal(Vec3 acceleration) {
    const float magnitude=std::hypot(acceleration.x,acceleration.y);
    const float t=std::clamp((magnitude-.06f)/(.16f-.06f),0.f,1.f);
    const float gain=t*t*(3.f-2.f*t);
    return {acceleration.x*gain,acceleration.y*gain,acceleration.z};
}
inline float motionDrag(float horizontal) {
    const float t=std::clamp(horizontal/.08f,0.f,1.f);
    return 3.5f - 2.5f*t;
}
