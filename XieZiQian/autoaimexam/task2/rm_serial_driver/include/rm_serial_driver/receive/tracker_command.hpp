#ifndef RM_SERIAL_DRIVER__RECEIVE__TRACKER_COMMAND_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__TRACKER_COMMAND_HPP_

#include <memory>

#include <rclcpp/rclcpp.hpp>
#include <std_srvs/srv/trigger.hpp>

#include "rm_serial_driver/packet.hpp"

namespace rm_serial_driver
{
/*
处理packet.reset_tracker和packet.change_target
把reset_tracker_client_、change_target_client_、resetTracker()、changeTarget()搬过来
*/

class TrackerCommandHandler : public HandlerBase
{
public:
  explicit TrackerCommandHandler(rclcpp::Node * node)
  : node_(node),
    reset_tracker_client_(node->create_client<std_srvs::srv::Trigger>("tracker/reset")),
    change_target_client_(node->create_client<std_srvs::srv::Trigger>("tracker/change"))
  {
  }

  void handle(const ReceivePacket & packet) override
  {
    if (packet.reset_tracker) {
      resetTracker();
    }

    if (packet.change_target) {
      changeTarget();
    }
  }

private:
  void resetTracker()
  {
    if (!reset_tracker_client_->service_is_ready()) {
      RCLCPP_WARN(node_->get_logger(), "Service not ready, skipping tracker reset");
      return;
    }

    auto request = std::make_shared<std_srvs::srv::Trigger::Request>();
    reset_tracker_client_->async_send_request(request);
    RCLCPP_INFO(node_->get_logger(), "Reset tracker!");
  }

  void changeTarget()
  {
    if (!change_target_client_->service_is_ready()) {
      RCLCPP_WARN(node_->get_logger(), "Service not ready, skipping target change");
      return;
    }

    auto request = std::make_shared<std_srvs::srv::Trigger::Request>();
    change_target_client_->async_send_request(request);
    RCLCPP_INFO(node_->get_logger(), "Change target!");
  }

  rclcpp::Node * node_;
  rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr reset_tracker_client_;
  rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr change_target_client_;
};

REGISTER_HANDLER(TrackerCommandHandler)//auto register

}

#endif
