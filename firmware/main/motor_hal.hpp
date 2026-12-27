#pragma once

#include "kinematics.hpp"

class IMotorDriver {
public:
    virtual ~IMotorDriver() = default;

    // Normalized motor command in [-1.0, +1.0]
    virtual void set_pwm(float left_pwm, float right_pwm) = 0;

    // Advances driver state: reads encoder deltas on real HW, steps physics in sim
    virtual void update(float dt_sec) = 0;

    // Latest measured wheel speeds (m/s)
    virtual WheelSpeeds read_wheel_speeds() const = 0;
};
