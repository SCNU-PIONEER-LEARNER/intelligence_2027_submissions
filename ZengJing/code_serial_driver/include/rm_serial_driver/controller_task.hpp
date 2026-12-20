#ifndef RM_SERIAL_DRIVER__CONTROLLER_TASK_HPP_
#define RM_SERIAL_DRIVER__CONTROLLER_TASK_HPP_
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>
#include <std_srvs/srv/trigger.hpp>
#include "rm_serial_driver/packet_codec.hpp"
namespace rm_serial_driver
{
class ControllerTask
{
public:
  explicit ControllerTask(rclcpp::Node * node);
  void handleControllerTaskCmd(const ControllerCommand & cmd);
private:
  void resetTracker();
  void changeTarget();
  rclcpp::Node * node_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr task_pub_;
  // Tracker reset service client
  rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr reset_tracker_client_;
  // Target change service cilent
  rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr change_target_client_;
};

}  // namespace rm_serial_driver

#endif  // RM_SERIAL_DRIVER__CONTROLLER_TASK_HPP_