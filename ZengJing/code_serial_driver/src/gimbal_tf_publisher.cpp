#include "rm_serial_driver/gimbal_tf_publisher.hpp"

#include <tf2/LinearMath/Quaternion.h>
#include <tf2_geometry_msgs/tf2_geometry_msgs.hpp>

namespace rm_serial_driver
{

GimbalTfPublisher::GimbalTfPublisher(rclcpp::Node * node)
: node_(node)
{
  timestamp_offset_ = node_->declare_parameter("timestamp_offset", 0.0);
  yaw_to_pitch_distance_ = node_->declare_parameter("yaw_to_pitch_distance", 0.0);
  tf_broadcaster_ = std::make_unique<tf2_ros::TransformBroadcaster>(*node_);
}

void GimbalTfPublisher::publish(const ReceivePacket & p)
{
  const auto stamp = node_->now() - rclcpp::Duration::from_seconds(timestamp_offset_);

  // odom -> yaw_link
  geometry_msgs::msg::TransformStamped yaw_t;
  yaw_t.header.stamp = stamp;
  yaw_t.header.frame_id = "odom";
  yaw_t.child_frame_id = "yaw_link";
  yaw_t.transform.translation.x = 0.0;
  yaw_t.transform.translation.y = 0.0;
  yaw_t.transform.translation.z = 0.0;
  tf2::Quaternion q_yaw;
  q_yaw.setRPY(p.roll, 0.0, p.yaw);
  yaw_t.transform.rotation = tf2::toMsg(q_yaw);

  // yaw_link -> pitch_link
  geometry_msgs::msg::TransformStamped pitch_t;
  pitch_t.header.stamp = stamp;
  pitch_t.header.frame_id = "yaw_link";
  pitch_t.child_frame_id = "pitch_link";
  pitch_t.transform.translation.x = -yaw_to_pitch_distance_;
  pitch_t.transform.translation.y = 0.0;
  pitch_t.transform.translation.z = 0.0;
  tf2::Quaternion q_pitch;
  q_pitch.setRPY(0.0, p.pitch, 0.0);
  pitch_t.transform.rotation = tf2::toMsg(q_pitch);

  tf_broadcaster_->sendTransform(yaw_t);
  tf_broadcaster_->sendTransform(pitch_t);
}

}  // namespace rm_serial_driver