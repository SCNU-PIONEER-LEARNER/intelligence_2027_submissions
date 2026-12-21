#include "rm_serial_driver/controller_task.hpp"
namespace rm_serial_driver
{
ControllerTask::ControllerTask(rclcpp::Node * node)
: node_(node)
{
  task_pub_ = node_->create_publisher<std_msgs::msg::String>("task_mode", 10);
  // Tracker reset service client
  reset_tracker_client_ = node_->create_client<std_srvs::srv::Trigger>("tracker/reset");
  // Target change service cilent
  change_target_client_ = node_->create_client<std_srvs::srv::Trigger>("tracker/change");
}
void ControllerTask::handleControllerTaskCmd(const ControllerCommand & cmd)
{
  if (cmd.reset_tracker) {
    resetTracker();
  }
  if (cmd.change_target) {
    changeTarget();
  }
  //具体就看和电控约定好的那个包，我不管你0，1，2代表什么，我直接关键字索引，这样就能少改很多代码了
  std_msgs::msg::String task;
  if (toTaskMode(cmd.task_mode) == TaskMode::aim)
    task.data = "aim";
  else if (toTaskMode(cmd.task_mode) == TaskMode::small_buff)
    task.data = "small_buff";
  else if (toTaskMode(cmd.task_mode) == TaskMode::large_buff)
    task.data = "large_buff";
  // 保底是自瞄
  else
    task.data = "aim";
  task_pub_->publish(task); //发布给视觉节点
}

void ControllerTask::resetTracker()
{
  if (!reset_tracker_client_->service_is_ready()) {
    RCLCPP_WARN(node_->get_logger(), "Service not ready, skipping tracker reset");
    return;
  }

  auto request = std::make_shared<std_srvs::srv::Trigger::Request>();
  reset_tracker_client_->async_send_request(request);
  RCLCPP_INFO(node_->get_logger(), "Reset tracker!");
}

void ControllerTask::changeTarget()
{
  if (!change_target_client_->service_is_ready()) {
    RCLCPP_WARN(node_->get_logger(), "Service not ready, skipping target change");
    return;
  }

  auto request = std::make_shared<std_srvs::srv::Trigger::Request>();
  change_target_client_->async_send_request(request);
  RCLCPP_INFO(node_->get_logger(), "Change target!");
}

}  // namespace rm_serial_driver