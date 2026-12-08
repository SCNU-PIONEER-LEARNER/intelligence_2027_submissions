#ifndef RM_SERIAL_DRIVER__RECEIVE__PLAY_STATE_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__PLAY_STATE_HPP_

#include <std_msgs/msg/string.hpp>

#include "rm_serial_driver/packet.hpp"
#include "rm_serial_driver/rm_serial_driver.hpp"

namespace rm_serial_driver
{
inline void RMSerialDriver::PlayState(const ReceivePacket & packet)
{
  std_msgs::msg::String record_controller;
  record_controller.data = packet.is_play ? "start" : "stop";
  record_controller_pub_->publish(record_controller);
}

}

#endif
