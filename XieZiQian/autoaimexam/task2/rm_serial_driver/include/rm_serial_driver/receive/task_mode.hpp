#ifndef RM_SERIAL_DRIVER__RECEIVE__TASK_MODE_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__TASK_MODE_HPP_

#include <memory>

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>

#include "rm_serial_driver/packet.hpp"

namespace rm_serial_driver
{
/*
处理packet.task_mode
把task_pub_搬过来
*/

class TaskModeHandler : public HandlerBase
{
public:
  explicit TaskModeHandler(rclcpp::Node * node)
  : pub_(node->create_publisher<std_msgs::msg::String>("task_mode", 10))
  {
  }

  void handle(const ReceivePacket & packet) override
  {
    std_msgs::msg::String task;

    if (packet.task_mode == 0) {
      task.data = "aim";
    } else if (packet.task_mode == 1) {
      task.data = "small_buff";
    } else if (packet.task_mode == 2) {
      task.data = "large_buff";
    } else {
      // 保底是自瞄
      task.data = "aim";
    }

    pub_->publish(task);
  }

private:
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr pub_;
};

REGISTER_HANDLER(TaskModeHandler)//auto register

}

#endif
