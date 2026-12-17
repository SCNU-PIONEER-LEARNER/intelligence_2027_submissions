#ifndef RM_SERIAL_DRIVER__CONTROLLER_PUBLISHER_HPP_
#define RM_SERIAL_DRIVER__CONTROLLER_PUBLISHER_HPP_
#include <map>
#include <memory>
#include <string>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/float32.hpp>
#include "rm_serial_driver/packet.hpp"
namespace rm_serial_driver
{
// 字段表 → 话题。
// 加字段：在表里加一行，其它地方不用动。
class ControllerPublisher
{
public:
  explicit ControllerPublisher(rclcpp::Node * node) : node_(node) {}
  void publish(const ReceivePacket & p)
  {
    for (const auto & b : kFloatFields) {
      std_msgs::msg::Float32 msg;
      msg.data = b.get(p);
      pub<std_msgs::msg::Float32>(b.topic)->publish(msg);
    }

    for (const auto & b : kBoolFields) {
      std_msgs::msg::Bool msg;
      msg.data = b.get(p);
      pub<std_msgs::msg::Bool>(b.topic)->publish(msg);
    }
  }

private:
  struct FloatField
  {
    const char * topic;
    float (*get)(const ReceivePacket &);
  };

  struct BoolField
  {
    const char * topic;
    bool (*get)(const ReceivePacket &);
  };

  //加字段就在这里加一行就可以了，啥类型的就加啥，float的加在float，bool的加在bool，后续如果还有别的就在创建一个表就完美了
  static constexpr FloatField kFloatFields[] = {
    {"bullet_speed", [](const ReceivePacket & p) { return p.bullet_speed; }},
    {"roll",         [](const ReceivePacket & p) { return p.roll; }},
    {"pitch",        [](const ReceivePacket & p) { return p.pitch; }},
    {"yaw",          [](const ReceivePacket & p) { return p.yaw; }},
  };

  static constexpr BoolField kBoolFields[] = {
    {"is_play",       [](const ReceivePacket & p) { return p.is_play != 0; }},
    {"reset_tracker", [](const ReceivePacket & p) { return static_cast<bool>(p.reset_tracker); }},
    {"change_target", [](const ReceivePacket & p) { return static_cast<bool>(p.change_target); }},
  };

  template <typename T>
  typename rclcpp::Publisher<T>::SharedPtr pub(const std::string & topic)
  {
    auto it = publishers_.find(topic);
    if (it != publishers_.end()) {
      return std::static_pointer_cast<rclcpp::Publisher<T>>(it->second);
    }
    auto p = node_->create_publisher<T>(topic, 10);
    publishers_[topic] = p;
    return p;
  }

  rclcpp::Node * node_;
  std::map<std::string, rclcpp::PublisherBase::SharedPtr> publishers_;
};

}  // namespace rm_serial_driver

#endif  // RM_SERIAL_DRIVER__CONTROLLER_PUBLISHER_HPP_