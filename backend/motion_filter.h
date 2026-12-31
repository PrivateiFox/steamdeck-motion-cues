#pragma once
#include <algorithm>
#include <cmath>

struct Vec3 {
    float x = 0.f, y = 0.f, z = 0.f;
};

inline float motionNorm(Vec3 v) { return std::sqrt(v.x*v.x + v.y*v.y + v.z*v.z); }
inline Vec3 motionSub(Vec3 a, Vec3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }

// Go S virtual controller reports X lateral, Y toward the screen top/bottom,
// Z normal to the screen in both observed scale formats. Rotate the
// accelerometer into the renderer's Deck body axes. Nominal gyro counts
// have an additional Z sign discrepancy (see goSNominalGyro).
inline Vec3 goSBody(Vec3 v) { return {v.x,-v.z,v.y}; }
// The nominal virtual Go S gyro reports screen-normal rotation with the
// opposite sign to its acceleration coordinate convention. Verified by
// controlled clockwise roll, pitch and tilted chair yaw on the actual Go S.
// Keep the separately observed legacy count path and native Deck untouched.
inline Vec3 goSNominalGyro(Vec3 rate) { return goSBody({rate.x,rate.y,-rate.z}); }
inline Vec3 legacyAccel(float x, float y, float z) {
    constexpr float scale = .0980665f;
    return goSBody({x*scale,y*scale,z*scale});
}
inline Vec3 legacyGyro(float x, float y, float z) {
    constexpr float scale = .05f * 3.14159265358979323846f / 180.f;
    return goSBody({x*scale,y*scale,z*scale});
}

inline float motionSmooth(float low,float high,float value) {
    const float t=std::clamp((value-low)/(high-low),0.f,1.f);
    return t*t*(3.f-2.f*t);
}
inline Vec3 motionCross(Vec3 a,Vec3 b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}

// Faster gravity convergence only when angular motion actually changes the
// gravity direction. A short, fading recovery avoids retaining a residual
// after manual pitch/roll, without treating ordinary yaw or translation as a
// new gravity estimate. Gates reduce the correction under strong acceleration
// or when gyro and accelerometer disagree substantially. Independently tuned
// on Go S traces; not a reconstruction of another motion-cue algorithm.
class TiltRecovery {
public:
    float update(Vec3 predictedGravity,Vec3 angularRate,float relativeError,
                 float separation,float dt) {
        constexpr float duration=1.5f;
        const float tilt=motionNorm(motionCross(predictedGravity,angularRate));
        const float magnitudeGate=1.f-motionSmooth(.08f,.25f,relativeError);
        const float separationGate=1.f-motionSmooth(.25f,.60f,separation);
        const float movingWeight=motionSmooth(.15f,.60f,tilt)*magnitudeGate;
        remaining_=std::max(0.f,remaining_-std::clamp(dt,0.f,.05f));
        if(movingWeight>.6f && separationGate>0.f) remaining_=duration;
        const float tail=motionSmooth(0.f,duration,remaining_)*
            (1.f-motionSmooth(.08f,.18f,relativeError))*
            (1.f-motionSmooth(.35f,.8f,motionNorm(angularRate)));
        return std::max(movingWeight,tail)*separationGate;
    }
    static float timeConstant(float weight) {return 3.f-2.65f*std::clamp(weight,0.f,1.f);}
private:
    float remaining_=0.f;
};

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
// An off-axis handheld device experiences inward acceleration during
// a turn. Cap the correction to a modest assumed lever arm; larger
// forward/braking signals and the opposite direction remain visible.
inline float turnForwardAllowance(Vec3 up, Vec3 gyro) {
    const float rate=motionNorm(gyro);
    if(rate<.20f) return 0.f;
    const float yaw=std::fabs(up.x*gyro.x+up.y*gyro.y+up.z*gyro.z);
    return std::min(.65f,.40f*yaw*yaw)*
        motionSmooth(.20f,.45f,yaw)*motionSmooth(.70f,.90f,yaw/rate);
}
// Both observed Go S virtual formats quantize acceleration near 0.01g.
// Averaging across ~120 ms suppresses the alternating quantization steps;
// the gradual deadband below two counts avoids visibly integrating them.
class LegacyHorizontalFilter {
public:
    Vec3 update(Vec3 lin, float dt, float forwardAllowance=0.f) {
        const float gain=-std::expm1(-std::clamp(dt,0.f,.25f)/.12f);
        state_.x+=gain*(lin.x-state_.x);
        state_.y+=gain*(lin.y-state_.y);
        state_.z=lin.z;
        allowance_+=gain*(forwardAllowance-allowance_);
        Vec3 filtered=filterHorizontal(state_,.18f,.30f);
        if(filtered.y>0.f) filtered.y=std::max(0.f,filtered.y-allowance_);
        return filtered;
    }
    void reset(){state_={};allowance_=0.f;}
private:
    Vec3 state_{};
    float allowance_=0.f;
};
inline float motionDrag(float horizontal) {
    const float t=std::clamp(horizontal/.08f,0.f,1.f);
    return 3.5f - 2.5f*t;
}
