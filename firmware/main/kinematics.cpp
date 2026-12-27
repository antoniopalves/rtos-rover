#include "kinematics.hpp"
#include <algorithm>

WheelSpeeds compute_wheel_speeds(float vx, float wz) {
    float vL = vx - (wz * kTrackWidthMeters) / 2.0f;
    float vR = vx + (wz * kTrackWidthMeters) / 2.0f;
    float final_vL = std::clamp(vL, -kMaxWheelSpeedMps, kMaxWheelSpeedMps);
    float final_vR = std::clamp(vR, -kMaxWheelSpeedMps, kMaxWheelSpeedMps);
    return WheelSpeeds{final_vL, final_vR};
}
