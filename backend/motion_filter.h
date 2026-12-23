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

// Initial gravity must not be captured while the user is tilting or moving
// the device. An idle shader wake can stall the compositor client long enough
// to reset fusion, so this guard applies on both startup and reconnection.
class GravityStartup {
public:
    bool update(Vec3 acceleration, float rotationRate, float dt,
                Vec3 &direction, float &magnitude) {
        const float mag=motionNorm(acceleration);
        if (mag<8.7f || mag>10.9f || rotationRate>.06f || dt<=0.f || dt>.05f) {
            resetWindow();
            return false;
        }
        const Vec3 normalized{acceleration.x/mag,acceleration.y/mag,acceleration.z/mag};
        if (duration_==0.f || motionNorm(motionSub(normalized,anchor_))>.035f ||
            std::fabs(mag-anchorMagnitude_)>.20f) {
            resetWindow();
            anchor_=normalized;
            anchorMagnitude_=mag;
        }
        sum_.x+=acceleration.x*dt; sum_.y+=acceleration.y*dt; sum_.z+=acceleration.z*dt;
        duration_+=dt;
        if (duration_<.35f) return false;
        const Vec3 mean{sum_.x/duration_,sum_.y/duration_,sum_.z/duration_};
        magnitude=motionNorm(mean);
        direction={mean.x/magnitude,mean.y/magnitude,mean.z/magnitude};
        return true;
    }
private:
    void resetWindow() {duration_=0.f;sum_={};}
    Vec3 anchor_{},sum_{};
    float anchorMagnitude_=0.f,duration_=0.f;
};

// Very small horizontal residuals are below the useful visual-motion threshold.
// Taper smoothly rather than clipping signs or changing the direction.
inline Vec3 filterHorizontal(Vec3 acceleration, float low=.06f, float high=.16f) {
    const float magnitude=std::hypot(acceleration.x,acceleration.y);
    const float t=std::clamp((magnitude-low)/(high-low),0.f,1.f);
    const float gain=t*t*(3.f-2.f*t);
    return {acceleration.x*gain,acceleration.y*gain,acceleration.z};
}
// The legacy Go S controller exposes 0.01g acceleration increments.
// Averaging across ~120 ms suppresses the alternating quantization steps;
// the gradual deadband below two counts avoids visibly integrating them.
class LegacyHorizontalFilter {
public:
    Vec3 update(Vec3 lin, float dt) {
        const float gain=-std::expm1(-std::clamp(dt,0.f,.25f)/.12f);
        state_.x+=gain*(lin.x-state_.x);
        state_.y+=gain*(lin.y-state_.y);
        state_.z=lin.z;
        return filterHorizontal(state_,.18f,.30f);
    }
    void reset(){state_={};}
private:
    Vec3 state_{};
};
inline float motionDrag(float horizontal) {
    const float t=std::clamp(horizontal/.08f,0.f,1.f);
    return 3.5f - 2.5f*t;
}
