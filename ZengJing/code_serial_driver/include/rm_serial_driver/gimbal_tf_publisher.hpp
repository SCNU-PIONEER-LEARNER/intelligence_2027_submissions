#ifndef RM_SERIAL_DRIVER__GIMBAL_TF_PUBLISHER_HPP_
#define RM_SERIAL_DRIVER__GIMBAL_TF_PUBLISHER_HPP_
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <tf2_ros/transform_broadcaster.h>
#include "rm_serial_driver/packet.hpp"
namespace rm_serial_driver
{
//把步兵协议里的这个处理逻辑拆出来
// 云台姿态 → TF。坐标轴/偏置变化只改这个文件。
class GimbalTfPublisher
{
public:
  explicit GimbalTfPublisher(rclcpp::Node * node);
  void publish(const ReceivePacket & p);
private:
  rclcpp::Node * node_;
  std::unique_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster_;
  double timestamp_offset_{0.0};
  double yaw_to_pitch_distance_{0.0};
};
}  // namespace rm_serial_driver
#endif  // RM_SERIAL_DRIVER__GIMBAL_TF_PUBLISHER_HPP_