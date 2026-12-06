#ifndef AIM_UTIL_ALIVE_PULSE_HPP_
#define AIM_UTIL_ALIVE_PULSE_HPP_

#include <chrono>
#include <memory>

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/int64.hpp>

namespace aim_util
{

class HeartBeatPublisher
{
public:
  using SharedPtr = std::shared_ptr<HeartBeatPublisher>;

  static SharedPtr create(rclcpp::Node * node);
  static SharedPtr create(rclcpp::Node * node, std::chrono::milliseconds period);

private:
  HeartBeatPublisher(rclcpp::Node * node, std::chrono::milliseconds period);

  std_msgs::msg::Int64 message_;
  rclcpp::Publisher<std_msgs::msg::Int64>::SharedPtr publisher_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace aim_util

#endif  // AIM_UTIL_ALIVE_PULSE_HPP_
