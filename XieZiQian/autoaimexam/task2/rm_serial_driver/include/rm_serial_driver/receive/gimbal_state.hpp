#ifndef RM_SERIAL_DRIVER__RECEIVE__GIMBAL_STATE_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__GIMBAL_STATE_HPP_

#include <memory>

#include <rclcpp/rclcpp.hpp>

#include <geometry_msgs/msg/transform_stamped.hpp>
#include <tf2/LinearMath/Quaternion.h>
#include <tf2_geometry_msgs/tf2_geometry_msgs.hpp>
#include <tf2_ros/transform_broadcaster.h>

#include "rm_serial_driver/packet.hpp"

namespace rm_serial_driver
{
/*
处理packet.roll、packet.pitch、packet.yaw
把tf_broadcaster_、timestamp_offset_搬过来
*/

class GimbalStateHandler : public HandlerBase
{
public:
  explicit GimbalStateHandler(rclcpp::Node * node)
  : node_(node),
    tf_broadcaster_(std::make_unique<tf2_ros::TransformBroadcaster>(*node)){}

  void handle(const ReceivePacket & packet) override
  {
    const double timestamp_offset = node_->get_parameter("timestamp_offset").as_double();

#if IS_SAME_AXIS__ 
    geometry_msgs::msg::TransformStamped t;
    t.header.stamp = node_->now() - rclcpp::Duration::from_seconds(timestamp_offset);
    t.header.frame_id = "odom";
    t.child_frame_id = "gimbal_link";

    tf2::Quaternion q;
    q.setRPY(packet.roll, packet.pitch, packet.yaw);
    t.transform.rotation = tf2::toMsg(q);
    tf_broadcaster_->sendTransform(t);
#else
    geometry_msgs::msg::TransformStamped odom2gimbal_yaw;
    odom2gimbal_yaw.header.stamp = node_->now() - rclcpp::Duration::from_seconds(timestamp_offset);
    odom2gimbal_yaw.header.frame_id = "odom";
    odom2gimbal_yaw.child_frame_id = "gimbal_yaw";

    tf2::Quaternion q_odom2gimbal_yaw;
    q_odom2gimbal_yaw.setRPY(0.0, 0.0, packet.yaw);
    odom2gimbal_yaw.transform.rotation = tf2::toMsg(q_odom2gimbal_yaw);
    tf_broadcaster_->sendTransform(odom2gimbal_yaw);

    geometry_msgs::msg::TransformStamped gimbal_pitch2link;
    gimbal_pitch2link.header.stamp = node_->now() - rclcpp::Duration::from_seconds(timestamp_offset);
    gimbal_pitch2link.header.frame_id = "gimbal_yaw";
    gimbal_pitch2link.child_frame_id = "gimbal_link";

    tf2::Quaternion q_gimbal_pitch2link;
    q_gimbal_pitch2link.setRPY(packet.roll, packet.pitch, 0.0);
    gimbal_pitch2link.transform.rotation = tf2::toMsg(q_gimbal_pitch2link);
    tf_broadcaster_->sendTransform(gimbal_pitch2link);
#endif
  }

private:
  rclcpp::Node * node_;
  std::unique_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster_;
};

REGISTER_HANDLER(GimbalStateHandler)//auto register

}

#endif
