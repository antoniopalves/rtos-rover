#pragma once

struct WheelSpeeds {
    float left;   // m/s
    float right;  // m/s
};

WheelSpeeds compute_wheel_speeds(float vx, float wz);

constexpr float kTrackWidthMeters = 0.175f;  // distance between left and right wheels (m)
constexpr float kMaxWheelSpeedMps = 0.50f;   // physical wheel speed limit (m/s)

