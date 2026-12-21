#include "rm_serial_driver/infantry_protocol.hpp"
#include <cstdint>
#include <vector>
#include <chrono>
#include <tf2/LinearMath/Quaternion.h>
#include <tf2_geometry_msgs/tf2_geometry_msgs.hpp>
namespace rm_serial_driver{
  InfantryProtocol::InfantryProtocol(rclcpp::Node * node)
  : Protocol(node)
{
   // for debug
    is_open_fire_control = node->declare_parameter("is_open_fire_control", true);
    publisher_ = std::make_unique<ControllerPublisher>(node_);
    tf_publisher_ = std::make_unique<GimbalTfPublisher>(node_);
    // Detect parameter clients
    color_sync=std::make_unique<ColorSync>(node_);
    // Tracker reset service client
    // Target change service cilent
    controller_task_=std::make_unique<ControllerTask>(node_);
}
    void InfantryProtocol::onReceivePacket(const ControllerCommand & cmd)
{
            color_sync_->syncDetectColorRequest(static_cast<uint8_t>(packet.detect_color));
            //是否要reset的逻辑，攻击目标转换的逻辑
            controller_task_->handleControllerTaskCmd(packet);
            publisher_->publish(cmd);          
            tf_publisher_->publish(packet);
            /////////////////收包的处理没有弄好，发包的解耦处理的没有问题，如果多加字段就得在这里声明函数还有重新加处理逻辑
            
}

void InfantryProtocol::receiveTopic(const std_msgs::msg::UInt8MultiArray::ConstSharedPtr msg)
{
  ///之前处理虚拟下位机发过来的包的时候给他写死了，现在转化成这样再去处理数据包
   codec_.copydata(msg->data.data(), msg->data.size());
   ControllerCommand cmd;
  if(codec_.decode(cmd)) {
    onReceivePacket(cmd);
  }
}
  void InfantryProtocol::sendArmorData(const auto_aim_interfaces::msg::GimbalCmd::ConstSharedPtr msg)
  {
      auto_aim_interfaces::msg::GimbalCmd cmd = *msg;
      if (!is_open_fire_control)
        cmd.fire = 1;
      //我把处理数据的逻辑放到了packet_codec里面，这样子我认为算是解耦了吧  
      // 20240329 ZY: Eliminate communication latency
                /////////默认给他设置成false，那样encode里面的逻辑就是处理armor的
      return codec_.encode(cmd,false);
  }
//两个函数都是属于协议层的，步兵协议只做解码就行了，这些检测异常和捕获异常就放到驱动层去做就好了，这样维护起来更简单那，也更加解耦
  void InfantryProtocol::sendBuffData(const auto_aim_interfaces::msg::GimbalCmd::ConstSharedPtr msg)
  {
    return codec_.encode(*msg,true);
  }
}//namespace rm_serial_driver