#ifndef RM_SERIAL_DRIVER__RECEIVE__BULLET_SPEED_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__BULLET_SPEED_HPP_

#include <std_msgs/msg/float32.hpp>

#include "rm_serial_driver/packet.hpp"
#include "rm_serial_driver/rm_serial_driver.hpp"

namespace rm_serial_driver
{
inline void RMSerialDriver::BulletSpeed(const ReceivePacket & packet)
{
  std_msgs::msg::Float32 bullet_speed;
  bullet_speed.data = packet.bullet_speed;
  bullet_speed_pub_->publish(bullet_speed);
}

}

#endif
