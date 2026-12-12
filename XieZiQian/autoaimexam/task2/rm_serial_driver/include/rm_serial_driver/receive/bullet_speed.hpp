#ifndef RM_SERIAL_DRIVER__RECEIVE__BULLET_SPEED_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__BULLET_SPEED_HPP_

#include <memory>

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/float32.hpp>

#include "rm_serial_driver/packet.hpp"

namespace rm_serial_driver
{
//处理packet.bullet_speed，把publisher般过来
class BulletSpeedHandler : public HandlerBase
{
public:
  explicit BulletSpeedHandler(rclcpp::Node * node)
  : pub_(node->create_publisher<std_msgs::msg::Float32>("bullet_speed", 10))
  {
  }

  void handle(const ReceivePacket & packet) override
  {
    std_msgs::msg::Float32 bullet_speed;
    bullet_speed.data = packet.bullet_speed;
    pub_->publish(bullet_speed);
  }

private:
  rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr pub_;
};

REGISTER_HANDLER(BulletSpeedHandler)//auto register

}

#endif
