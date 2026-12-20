#include "rm_serial_driver/color_sync.hpp"
#include <chrono>
namespace rm_serial_driver
{
ColorSync::ColorSync(rclcpp::Node * node)
: node_(node)
{
  if_calib = node_->declare_parameter("if_calib", false);

  // Detect parameter clients
  armor_detector_param_client_ =
    std::make_shared<rclcpp::AsyncParametersClient>(node_, "armor_detector");
  buff_detector_param_client_ =
    std::make_shared<rclcpp::AsyncParametersClient>(node_, "buff_detector");
}

void ColorSync::syncDetectColorRequest(uint8_t color)
{
  if (has_desired_detect_color_.load() &&
    color == desired_detect_color_.load())
  {
    return;
  }
  desired_detect_color_.store(color);
  has_desired_detect_color_.store(true);
  detect_color_param_version_.fetch_add(1);
  armor_detect_color_synced_.store(false);
  buff_detect_color_synced_.store(false);
  //判断上方的逻辑是否同步好了
  /////////////////////这里有一个我发现的严重问题，如果视觉挂了，那么就会一直发送修改变量的请求，一直轰炸服务器，具体怎么优化，我觉得要加一个重复次数的判断，如果短期内一直重复，那就是有问题的
  setParam(rclcpp::Parameter("detect_color", static_cast<int>(color)));
}

void ColorSync::setParam(const rclcpp::Parameter & param)
{
  const auto request_color = static_cast<uint8_t>(param.as_int());
  const auto request_version = detect_color_param_version_.load();

  auto set_detector_param =
    [this, &param, request_color, request_version](
      const char * detector_name, const rclcpp::AsyncParametersClient::SharedPtr & client,
      ResultFuturePtr & future, std::atomic_bool * synced) {
      if (synced->load()) {
        return;
      }

      if (!client->service_is_ready()) {
        if (this->if_calib) return;  // 如果正在标定，跳过报错。不需要改参数，calibrate.py自动处理
        RCLCPP_WARN_THROTTLE(
          node_->get_logger(), *node_->get_clock(), 1000,
          "%s parameter service not ready, skipping detect_color set", detector_name);
        return;
      }

      if (
        future.valid() &&
        future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return;
      }

      RCLCPP_INFO(
        node_->get_logger(), "Setting %s detect_color to %ld...", detector_name, param.as_int());
      future = client->set_parameters(
      {param}, [this, param, detector_name, request_color, request_version, synced](
                 const ResultFuturePtr & results) {
        for (const auto & result : results.get()) {
          if (!result.successful) {
            RCLCPP_ERROR(
              node_->get_logger(), "Failed to set %s detect_color: %s", detector_name,
              result.reason.c_str());
            return;
          }
        }
        RCLCPP_INFO(
          node_->get_logger(), "Successfully set %s detect_color to %ld!", detector_name,
          param.as_int());
        if (
          request_version == detect_color_param_version_.load() &&
          request_color == desired_detect_color_.load()) {
          synced->store(true);
        }
      });
    };

  set_detector_param(
    "armor_detector", armor_detector_param_client_, armor_set_param_future_,
    &armor_detect_color_synced_);
  set_detector_param(
    "buff_detector", buff_detector_param_client_, buff_set_param_future_,
    &buff_detect_color_synced_);
}

}  // namespace rm_serial_driver