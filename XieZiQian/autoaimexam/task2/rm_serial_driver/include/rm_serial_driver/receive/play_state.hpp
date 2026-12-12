#ifndef RM_SERIAL_DRIVER__RECEIVE__PLAY_STATE_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__PLAY_STATE_HPP_

#include <memory>

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>

#include "rm_serial_driver/packet.hpp"

namespace rm_serial_driver
{
/*
处理packet.is_play
把record_controller_pub_搬过来
*/

class PlayStateHandler : public HandlerBase
{
public:
  explicit PlayStateHandler(rclcpp::Node * node)
  : pub_(node->create_publisher<std_msgs::msg::String>("record_controller", 10))
  {
  }

  void handle(const ReceivePacket & packet) override
  {
    std_msgs::msg::String record_controller;
    record_controller.data = packet.is_play ? "start" : "stop";
    pub_->publish(record_controller);
  }

private:
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr pub_;
};

REGISTER_HANDLER(PlayStateHandler)//auto register

}

#endif
