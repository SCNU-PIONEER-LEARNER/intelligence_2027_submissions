#ifndef RM_SERIAL_DRIVER__RECEIVE__DETECT_COLOR_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__DETECT_COLOR_HPP_

#include <chrono>
#include <future>
#include <memory>
#include <vector>

#include <rcl_interfaces/msg/set_parameters_result.hpp>
#include <rclcpp/rclcpp.hpp>

#include "rm_serial_driver/packet.hpp"

namespace rm_serial_driver
{
/*
处理packet.detect_color，
把detector_param_client_、set_param_future_、initial_set_param_、previous_receive_color_ 
和setParam()搬过来
*/

class DetectColorHandler : public HandlerBase
{
public:
  explicit DetectColorHandler(rclcpp::Node * node)
  : node_(node),
    detector_param_client_(std::make_shared<rclcpp::AsyncParametersClient>(node, "armor_detector")){}

  void handle(const ReceivePacket & packet) override
  {
    if (!initial_set_param_ || packet.detect_color != previous_receive_color_) {
      setParam(rclcpp::Parameter("detect_color", packet.detect_color));
      previous_receive_color_ = packet.detect_color;
    }
  }

private:
  using ResultFuturePtr =
    std::shared_future<std::vector<rcl_interfaces::msg::SetParametersResult>>;

  void setParam(const rclcpp::Parameter & param)
  {
    if (
      !set_param_future_.valid() ||
      set_param_future_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
      RCLCPP_INFO(node_->get_logger(), "Setting detect_color to %ld...", param.as_int());
      set_param_future_ = detector_param_client_->set_parameters(
        {param}, [this, param](const ResultFuturePtr & results) {
          for (const auto & result : results.get()) {
            if (!result.successful) {
              RCLCPP_ERROR(
                node_->get_logger(), "Failed to set parameter: %s", result.reason.c_str());
              return;
            }
          }
          RCLCPP_INFO(node_->get_logger(), "Successfully set detect_color to %ld!", param.as_int());
          initial_set_param_ = true;
        });
    }
  }

  rclcpp::Node * node_;
  rclcpp::AsyncParametersClient::SharedPtr detector_param_client_;
  ResultFuturePtr set_param_future_;
  bool initial_set_param_ = false;
  uint8_t previous_receive_color_ = 0;
};

REGISTER_HANDLER(DetectColorHandler)//auto register

}

#endif
