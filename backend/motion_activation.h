#pragma once

#include <algorithm>
#include <cmath>

// A local IMU-only heuristic, not a vehicle classifier with a ground-truth
// dataset. Never infer location or suppress manual control.
class MotionActivation {
public:
    MotionActivation(bool idlePower, bool autoVehicle)
        : idlePower_(idlePower), autoVehicle_(autoVehicle), awake_(!idlePower) {}

    bool update(float dt, bool valid, float horizontal, float vertical, float gyroRate, float dotSpeed) {
        dt = std::clamp(dt, 0.f, 0.25f);
        if (!valid || !std::isfinite(horizontal) || !std::isfinite(vertical) ||
            !std::isfinite(gyroRate) || !std::isfinite(dotSpeed)) {
            evidence_ = hold_ = wakeTime_ = quietTime_ = 0.f;
            awake_ = !idlePower_;
            return false;
        }
        // Moderate, sustained horizontal acceleration with little handheld
        // rotation/vertical impact is consistent with riding in a vehicle.
        // Walking, deliberately moving the device, etc. can still fool it.
        if (autoVehicle_) {
            const bool plausible = horizontal >= 0.16f && horizontal <= 3.5f &&
                                    std::fabs(vertical) < 0.9f && gyroRate < 0.35f;
            evidence_ = std::clamp(evidence_ + dt * (plausible ? 1.f : -0.75f), 0.f, 3.f);
            if (evidence_ >= 1.5f) hold_ = 60.f;
            else hold_ = std::max(0.f, hold_ - dt);
        }

        if (idlePower_) {
            // Wake promptly on meaningful motion; hysteresis and a quiet hold
            // prevent flicker. Finish the existing dots' glide before sleeping.
            if (horizontal >= 0.18f) wakeTime_ += dt;
            else wakeTime_ = 0.f;
            if (horizontal >= 0.45f || wakeTime_ >= 0.12f) {
                awake_ = true;
                quietTime_ = 0.f;
            }
            if (horizontal <= 0.12f && dotSpeed <= 6.f) {
                quietTime_ += dt;
                if (quietTime_ >= 3.f) awake_ = false;
            } else quietTime_ = 0.f;
        }
        return awake_ && (!autoVehicle_ || hold_ > 0.f);
    }

    bool vehicleLikely() const { return autoVehicle_ && hold_ > 0.f; }
private:
    bool idlePower_, autoVehicle_, awake_;
    float evidence_ = 0.f, hold_ = 0.f, wakeTime_ = 0.f, quietTime_ = 0.f;
};
