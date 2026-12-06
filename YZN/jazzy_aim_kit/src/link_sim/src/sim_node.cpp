// Copyright (c) 2026 tomoon
// Licensed under the Apache-2.0 License.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/u_int8_multi_array.hpp>
#include <std_msgs/msg/float64_multi_array.hpp>

#include "link_sim/frame_codec.hpp"
#include "link_sim/servo_dynamics.hpp"
#include "link_sim/noise_gen.hpp"

namespace link_sim
{
/**
  * @brief Virtual lower board: publishes telemetry and validates control frames.
  * @details Publishes 20-byte ReceivePacket telemetry on packet_topic and subscribes
  *          to 29-byte SendPacket commands on command_topic. Valid commands are
  *          decoded and exposed as Float64MultiArray for inspection/testing.
  */
class SimNode : public rclcpp::Node
{
public:
  explicit SimNode(const rclcpp::NodeOptions & options)
  : Node("link_sim", options)
  {
    profile_.seed = static_cast<uint32_t>(declare_parameter("seed", 90));
    profile_.mode = parseDataMode(declare_parameter("data_mode", std::string("smooth")));
    const double rate_hz = declare_parameter("rate_hz", 100.0);
    command_timeout_sec_ = declare_parameter("command_timeout_sec", 0.25);
    if (!std::isfinite(rate_hz) || !std::isfinite(command_timeout_sec_) ||
      rate_hz <= 0.0 || command_timeout_sec_ <= 0.0) {
      throw std::invalid_argument{"rate_hz and command_timeout_sec must be positive"};
    }

    const auto topic = declare_parameter("packet_topic", std::string("/receive_packet"));
    packet_pub_ =
      create_publisher<std_msgs::msg::UInt8MultiArray>(topic, rclcpp::QoS(10).reliable());

    const auto command_topic =
      declare_parameter("command_topic", std::string("/send_packet"));
    command_pub_ = create_publisher<std_msgs::msg::Float64MultiArray>(
      declare_parameter("decoded_command_topic", std::string("/link_sim/command")), 10);
    state_pub_ = create_publisher<std_msgs::msg::Float64MultiArray>(
      declare_parameter("state_topic", std::string("/link_sim/state")), 10);

    GimbalDynamicsConfig dynamics_config;
    dynamics_config.max_yaw_velocity = declare_parameter("max_yaw_velocity", 6.0);
    dynamics_config.max_pitch_velocity = declare_parameter("max_pitch_velocity", 4.0);
    dynamics_config.max_yaw_acceleration = declare_parameter("max_yaw_acceleration", 30.0);
    dynamics_config.max_pitch_acceleration = declare_parameter("max_pitch_acceleration", 20.0);
    dynamics_config.position_gain = declare_parameter("position_gain", 18.0);
    dynamics_config.velocity_gain = declare_parameter("velocity_gain", 8.0);
    dynamics_config.min_pitch = declare_parameter("min_pitch", -1.20);
    dynamics_config.max_pitch = declare_parameter("max_pitch", 1.20);
    if (!std::isfinite(dynamics_config.max_yaw_velocity) ||
      !std::isfinite(dynamics_config.max_pitch_velocity) ||
      !std::isfinite(dynamics_config.max_yaw_acceleration) ||
      !std::isfinite(dynamics_config.max_pitch_acceleration) ||
      !std::isfinite(dynamics_config.position_gain) ||
      !std::isfinite(dynamics_config.velocity_gain) ||
      !std::isfinite(dynamics_config.min_pitch) || !std::isfinite(dynamics_config.max_pitch) ||
      dynamics_config.max_yaw_velocity <= 0.0 ||
      dynamics_config.max_pitch_velocity <= 0.0 ||
      dynamics_config.max_yaw_acceleration <= 0.0 ||
      dynamics_config.max_pitch_acceleration <= 0.0 ||
      dynamics_config.position_gain < 0.0 || dynamics_config.velocity_gain < 0.0 ||
      dynamics_config.min_pitch >= dynamics_config.max_pitch)
    {
      throw std::invalid_argument{"invalid gimbal dynamics parameters"};
    }
    dynamics_ = std::make_unique<GimbalDynamics>(dynamics_config);
    command_sub_ = create_subscription<std_msgs::msg::UInt8MultiArray>(
      command_topic, rclcpp::QoS(10).reliable(),
      std::bind(&SimNode::receiveCommand, this, std::placeholders::_1));

    const auto period = std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::duration<double>(1.0 / rate_hz));
    last_update_ = std::chrono::steady_clock::now();
    timer_ = create_wall_timer(period, std::bind(&SimNode::publishFrame, this));

    RCLCPP_INFO(
      get_logger(), "virtual lower board: '%s' at %.1f Hz, mode=%s, seed=%u", topic.c_str(),
      rate_hz, dataModeName(profile_.mode), profile_.seed);
    RCLCPP_INFO(
      get_logger(), "virtual lower board: listening for commands on '%s'", command_topic.c_str());
  }

private:
  /// Build one frame, append CRC16 and publish the raw bytes.
  void publishFrame()
  {
    const auto now = std::chrono::steady_clock::now();
    const double dt = std::chrono::duration<double>(now - last_update_).count();
    last_update_ = now;

    auto packet = makeFrame(profile_, frame_index_++);
    if (!dynamics_->initialized()) {
      dynamics_->initialize(packet.yaw, packet.pitch);
    }
    const bool command_fresh = latest_command_valid_ &&
      std::chrono::duration<double>(now - last_command_time_).count() <= command_timeout_sec_;
    dynamics_->step(command_fresh ? &latest_command_ : nullptr, dt);
    const auto & state = dynamics_->state();
    packet.yaw = static_cast<float>(state.yaw);
    packet.pitch = static_cast<float>(state.pitch);

    std_msgs::msg::UInt8MultiArray message;
    message.data = encodeFrame(packet);
    packet_pub_->publish(message);

    std_msgs::msg::Float64MultiArray state_message;
    // [yaw, yaw_velocity, pitch, pitch_velocity, yaw_error, pitch_error, control, fire]
    state_message.data = {
      state.yaw, state.yaw_velocity, state.pitch, state.pitch_velocity,
      state.yaw_error, state.pitch_error,
      command_fresh ? static_cast<double>(latest_command_.control) : 0.0,
      command_fresh ? static_cast<double>(latest_command_.fire) : 0.0};
    state_pub_->publish(state_message);
  }

  void receiveCommand(const std_msgs::msg::UInt8MultiArray::ConstSharedPtr message)
  {
    link_sim::SendPacket packet;
    if (!decodeSendFrame(message->data, packet)) {
      ++rejected_command_count_;
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 1000,
        "Rejected command frame (size=%zu, total rejected=%llu)", message->data.size(),
        static_cast<unsigned long long>(rejected_command_count_));
      return;
    }

    ++accepted_command_count_;
    latest_command_ = packet;
    latest_command_valid_ = true;
    last_command_time_ = std::chrono::steady_clock::now();
    std_msgs::msg::Float64MultiArray decoded;
    // Field order: control, fire, yaw, yaw_vel, yaw_acc, pitch, pitch_vel, pitch_acc.
    decoded.data = {
      static_cast<double>(packet.control), static_cast<double>(packet.fire),
      static_cast<double>(packet.yaw), static_cast<double>(packet.yaw_vel),
      static_cast<double>(packet.yaw_acc), static_cast<double>(packet.pitch),
      static_cast<double>(packet.pitch_vel), static_cast<double>(packet.pitch_acc)};
    command_pub_->publish(decoded);

    RCLCPP_INFO_THROTTLE(
      get_logger(), *get_clock(), 1000,
      "Accepted command #%llu: control=%u fire=%u yaw=%.3f pitch=%.3f",
      static_cast<unsigned long long>(accepted_command_count_), packet.control, packet.fire,
      packet.yaw, packet.pitch);
  }

  FrameProfile profile_;
  uint64_t frame_index_ = 0;
  rclcpp::Publisher<std_msgs::msg::UInt8MultiArray>::SharedPtr packet_pub_;
  rclcpp::Publisher<std_msgs::msg::Float64MultiArray>::SharedPtr command_pub_;
  rclcpp::Publisher<std_msgs::msg::Float64MultiArray>::SharedPtr state_pub_;
  rclcpp::Subscription<std_msgs::msg::UInt8MultiArray>::SharedPtr command_sub_;
  std::unique_ptr<GimbalDynamics> dynamics_;
  link_sim::SendPacket latest_command_{};
  bool latest_command_valid_ = false;
  double command_timeout_sec_ = 0.25;
  std::chrono::steady_clock::time_point last_update_;
  std::chrono::steady_clock::time_point last_command_time_;
  uint64_t accepted_command_count_ = 0;
  uint64_t rejected_command_count_ = 0;
  rclcpp::TimerBase::SharedPtr timer_;
};
}  // namespace link_sim

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<link_sim::SimNode>(rclcpp::NodeOptions()));
  rclcpp::shutdown();
  return 0;
}
