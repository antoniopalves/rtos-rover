#include "sim_motor_driver.hpp"

#include <algorithm>

// Construtor: inicializa tau_ com o valor recebido
SimMotorDriver::SimMotorDriver(float time_constant_sec)
    : tau_(time_constant_sec) {}

void SimMotorDriver::set_pwm(float left_pwm, float right_pwm) {
    pwm_left_ = std::clamp(left_pwm, -1.0f, 1.0f);
    pwm_right_ = std::clamp(right_pwm, -1.0f, 1.0f);
}

void SimMotorDriver::update(float dt_sec) {
    // TODO 2:
    // 1. Calcula: float alpha = std::clamp(dt_sec / tau_, 0.0f, 1.0f);
    float alpha = std::clamp(dt_sec / tau_, 0.0f, 1.0f);
    // 2. Calcula as velocidades alvo (m/s):
    float target_left  = pwm_left_  * kMaxWheelSpeedMps;
    float target_right = pwm_right_ * kMaxWheelSpeedMps;
    // 3. Atualiza measured_.left e measured_.right com o filtro de 1.a ordem:
    measured_.left  += alpha * (target_left  - measured_.left);
    measured_.right += alpha * (target_right - measured_.right);
}

WheelSpeeds SimMotorDriver::read_wheel_speeds() const {
    // TODO 3: devolve measured_
    return measured_;
}
