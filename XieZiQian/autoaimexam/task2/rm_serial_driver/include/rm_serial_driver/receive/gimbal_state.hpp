#ifndef RM_SERIAL_DRIVER__RECEIVE__GIMBAL_STATE_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__GIMBAL_STATE_HPP_

#include <tf2/LinearMath/Quaternion.h>
#include <tf2_geometry_msgs/tf2_geometry_msgs.hpp>

#include "rm_serial_driver/packet.hpp"
#include "rm_serial_driver/rm_serial_driver.hpp"

namespace rm_serial_driver
{
inline void RMSerialDriver::GimbalState(const ReceivePacket & packet)
{
  timestamp_offset_ = this->get_parameter("timestamp_offset").as_double();

#if IS_SAME_AXIS__
  geometry_msgs::msg::TransformStamped t;
  t.header.stamp =
    this->now() - rclcpp::Duration::from_seconds(timestamp_offset_);
  t.header.frame_id = "odom";
  t.child_frame_id = "gimbal_link";

  tf2::Quaternion q;
  q.setRPY(packet.roll, packet.pitch, packet.yaw);
  t.transform.rotation = tf2::toMsg(q);
  tf_broadcaster_->sendTransform(t);
#else
  geometry_msgs::msg::TransformStamped odom2gimbal_yaw;
  odom2gimbal_yaw.header.stamp =
    this->now() - rclcpp::Duration::from_seconds(timestamp_offset_);
  odom2gimbal_yaw.header.frame_id = "odom";
  odom2gimbal_yaw.child_frame_id = "gimbal_yaw";

  tf2::Quaternion q_odom2gimbal_yaw;
  q_odom2gimbal_yaw.setRPY(0.0, 0.0, packet.yaw);
  odom2gimbal_yaw.transform.rotation = tf2::toMsg(q_odom2gimbal_yaw);
  tf_broadcaster_->sendTransform(odom2gimbal_yaw);

  geometry_msgs::msg::TransformStamped gimbal_pitch2link;
  gimbal_pitch2link.header.stamp =
    this->now() - rclcpp::Duration::from_seconds(timestamp_offset_);
  gimbal_pitch2link.header.frame_id = "gimbal_yaw";
  gimbal_pitch2link.child_frame_id = "gimbal_link";

  tf2::Quaternion q_gimbal_pitch2link;
  q_gimbal_pitch2link.setRPY(packet.roll, packet.pitch, 0.0);
  gimbal_pitch2link.transform.rotation = tf2::toMsg(q_gimbal_pitch2link);
  tf_broadcaster_->sendTransform(gimbal_pitch2link);
#endif
}

}

#endif
