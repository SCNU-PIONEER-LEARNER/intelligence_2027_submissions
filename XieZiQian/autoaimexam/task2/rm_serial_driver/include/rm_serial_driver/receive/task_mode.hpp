#ifndef RM_SERIAL_DRIVER__RECEIVE__TASK_MODE_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__TASK_MODE_HPP_

#include <std_msgs/msg/string.hpp>

#include "rm_serial_driver/packet.hpp"
#include "rm_serial_driver/rm_serial_driver.hpp"

namespace rm_serial_driver
{
inline void RMSerialDriver::TaskMode(const ReceivePacket & packet)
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

  task_pub_->publish(task);
}

}

#endif
