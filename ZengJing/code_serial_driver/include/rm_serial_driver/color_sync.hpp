#ifndef RM_SERIAL_DRIVER__COLOR_SYNC_HPP_
#define RM_SERIAL_DRIVER__COLOR_SYNC_HPP_

#include <atomic>
#include <cstdint>
#include <future>
#include <memory>
#include <vector>

#include <rclcpp/rclcpp.hpp>

namespace rm_serial_driver
{

class ColorSync
{
public:
  explicit ColorSync(rclcpp::Node * node);

  void syncDetectColorRequest(uint8_t color);

private:
  void setParam(const rclcpp::Parameter & param);

  using ResultFuturePtr = std::shared_future<std::vector<rcl_interfaces::msg::SetParametersResult>>;

  rclcpp::Node * node_;
  // Detect parameter clients
  rclcpp::AsyncParametersClient::SharedPtr armor_detector_param_client_;
  rclcpp::AsyncParametersClient::SharedPtr buff_detector_param_client_;
  std::atomic_bool has_desired_detect_color_ = false;
  std::atomic<uint8_t> desired_detect_color_ = 0;
  std::atomic_size_t detect_color_param_version_ = 0;
  std::atomic_bool armor_detect_color_synced_ = false;
  std::atomic_bool buff_detect_color_synced_ = false;
  ResultFuturePtr armor_set_param_future_;
  ResultFuturePtr buff_set_param_future_;
  bool if_calib = false;
};

}  // namespace rm_serial_driver

#endif  // RM_SERIAL_DRIVER__COLOR_SYNC_HPP_