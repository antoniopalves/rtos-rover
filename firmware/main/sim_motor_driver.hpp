#pragma once

#include "motor_hal.hpp"

class SimMotorDriver : public IMotorDriver {
public:
    explicit SimMotorDriver(float time_constant_sec = 0.15f);

    void set_pwm(float left_pwm, float right_pwm) override;
    void update(float dt_sec) override;
    WheelSpeeds read_wheel_speeds() const override;

private:
    float tau_;
    float pwm_left_ = 0.0f;
    float pwm_right_ = 0.0f;
    WheelSpeeds measured_{0.0f, 0.0f};
};
