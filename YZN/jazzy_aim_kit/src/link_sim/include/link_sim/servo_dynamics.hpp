// Copyright (c) 2026 tomoon
// Licensed under the Apache-2.0 License.
#ifndef LINK_SIM__GIMBAL_DYNAMICS_HPP_
#define LINK_SIM__GIMBAL_DYNAMICS_HPP_

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "link_sim/frame.hpp"

namespace link_sim
{
struct GimbalDynamicsConfig
{
  double max_yaw_velocity = 6.0;       // rad/s
  double max_pitch_velocity = 4.0;     // rad/s
  double max_yaw_acceleration = 30.0;  // rad/s^2
  double max_pitch_acceleration = 20.0;// rad/s^2
  double position_gain = 18.0;         // 1/s^2
  double velocity_gain = 8.0;          // 1/s
  double min_pitch = -1.20;            // rad
  double max_pitch = 1.20;             // rad
};

struct GimbalState
{
  double yaw = 0.0;
  double yaw_velocity = 0.0;
  double pitch = 0.0;
  double pitch_velocity = 0.0;
  double yaw_error = 0.0;
  double pitch_error = 0.0;
};

inline double clampMagnitude(double value, double limit)
{
  return std::clamp(value, -limit, limit);
}

inline double wrapAngle(double angle)
{
  constexpr double kTwoPi = 6.28318530717958647692;
  return std::remainder(angle, kTwoPi);
}

/** A bounded second-order gimbal plant driven by the existing SendPacket fields. */
class GimbalDynamics
{
public:
  explicit GimbalDynamics(GimbalDynamicsConfig config = {}) : config_(config) {}

  void initialize(double yaw, double pitch)
  {
    state_.yaw = wrapAngle(yaw);
    state_.pitch = std::clamp(pitch, config_.min_pitch, config_.max_pitch);
    state_.yaw_velocity = state_.pitch_velocity = 0.0;
    initialized_ = true;
  }

  void step(const link_sim::SendPacket * command, double dt)
  {
    if (!initialized_) initialize(0.0, 0.0);
    dt = std::clamp(dt, 0.0, 0.05);
    if (dt <= 0.0) return;

    double yaw_target = state_.yaw;
    double pitch_target = state_.pitch;
    double yaw_velocity_target = 0.0;
    double pitch_velocity_target = 0.0;
    double yaw_acc_feedforward = 0.0;
    double pitch_acc_feedforward = 0.0;
    const bool active = command != nullptr && command->control != 0;
    if (active) {
      yaw_target = command->yaw;
      pitch_target = std::clamp(
        static_cast<double>(command->pitch), config_.min_pitch, config_.max_pitch);
      yaw_velocity_target = clampMagnitude(command->yaw_vel, config_.max_yaw_velocity);
      pitch_velocity_target = clampMagnitude(command->pitch_vel, config_.max_pitch_velocity);
      yaw_acc_feedforward = command->yaw_acc;
      pitch_acc_feedforward = command->pitch_acc;
    }

    state_.yaw_error = wrapAngle(yaw_target - state_.yaw);
    state_.pitch_error = pitch_target - state_.pitch;
    const double yaw_acc = clampMagnitude(
      yaw_acc_feedforward + config_.position_gain * state_.yaw_error +
        config_.velocity_gain * (yaw_velocity_target - state_.yaw_velocity),
      config_.max_yaw_acceleration);
    const double pitch_acc = clampMagnitude(
      pitch_acc_feedforward + config_.position_gain * state_.pitch_error +
        config_.velocity_gain * (pitch_velocity_target - state_.pitch_velocity),
      config_.max_pitch_acceleration);

    state_.yaw_velocity = clampMagnitude(
      state_.yaw_velocity + yaw_acc * dt, config_.max_yaw_velocity);
    state_.pitch_velocity = clampMagnitude(
      state_.pitch_velocity + pitch_acc * dt, config_.max_pitch_velocity);
    state_.yaw = wrapAngle(state_.yaw + state_.yaw_velocity * dt);
    state_.pitch = std::clamp(
      state_.pitch + state_.pitch_velocity * dt, config_.min_pitch, config_.max_pitch);
    if (state_.pitch == config_.min_pitch || state_.pitch == config_.max_pitch) {
      state_.pitch_velocity = 0.0;
    }
    state_.yaw_error = wrapAngle(yaw_target - state_.yaw);
    state_.pitch_error = pitch_target - state_.pitch;
  }

  const GimbalState & state() const { return state_; }
  bool initialized() const { return initialized_; }

private:
  GimbalDynamicsConfig config_;
  GimbalState state_;
  bool initialized_ = false;
};
}  // namespace link_sim
#endif  // LINK_SIM__GIMBAL_DYNAMICS_HPP_
