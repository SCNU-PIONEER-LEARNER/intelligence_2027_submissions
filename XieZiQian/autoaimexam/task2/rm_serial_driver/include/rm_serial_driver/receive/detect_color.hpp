#ifndef RM_SERIAL_DRIVER__RECEIVE__DETECT_COLOR_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__DETECT_COLOR_HPP_

#include "rm_serial_driver/packet.hpp"
#include "rm_serial_driver/rm_serial_driver.hpp"

namespace rm_serial_driver
{
inline void RMSerialDriver::DetectColor(const ReceivePacket & packet)
{
  if (!initial_set_param_ || packet.detect_color != previous_receive_color_) {
    setParam(rclcpp::Parameter("detect_color", packet.detect_color));
    previous_receive_color_ = packet.detect_color;
  }
}

}

#endif
