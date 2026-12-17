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
    if_calib = node_->declare_parameter("if_calib", false);
    publisher_ = std::make_unique<ControllerPublisher>(node_);
    tf_publisher_ = std::make_unique<GimbalTfPublisher>(node_);
    task_pub_ = node_->create_publisher<std_msgs::msg::String>("task_mode", 10);
    // Detect parameter clients
    armor_detector_param_client_ =
      std::make_shared<rclcpp::AsyncParametersClient>(node, "armor_detector");
    buff_detector_param_client_ =
      std::make_shared<rclcpp::AsyncParametersClient>(node, "buff_detector");

    // Tracker reset service client
    reset_tracker_client_ = node->create_client<std_srvs::srv::Trigger>("tracker/reset");

    // Target change service cilent
    change_target_client_ = node->create_client<std_srvs::srv::Trigger>("tracker/change");
}
    void InfantryProtocol::onReceivePacket(const ControllerCommand & cmd)
{
            syncDetectColorRequest(static_cast<uint8_t>(cmd.detect_color));
            //是否要reset的逻辑，攻击目标转换的逻辑
            handleControllerTaskCmd(cmd);
            publisher_->publish(packet);          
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
  void InfantryProtocol::syncDetectColorRequest(uint8_t color)
  {
    if ( !has_desired_detect_color_.load() ||packet_detect_color != desired_detect_color_.load())
              {
                return;
              }
              desired_detect_color_.store(color);
              has_desired_detect_color_.store(true);
              detect_color_param_version_.fetch_add(1);
              armor_detect_color_synced_.store(false);
              buff_detect_color_synced_.store(false);
              //判断上方的逻辑是否同步好了
            
              setParam(rclcpp::Parameter("detect_color", static_cast<int>(color)));
            

  }
  void InfantryProtocol::handleControllerTaskCmd(const ControllerCommand & cmd)
  {
  if (cmd.reset_tracker) {
              resetTracker();
            }

            if (cmd.change_target) {
              changeTarget();
            }
            //具体就看和电控约定好的那个包，我不管你0，1，2代表什么，我直接关键字索引，这样就能少改很多代码了
            std_msgs::msg::String task;
            if (cmd.task_mode == ControllerCommand::Task::aim)
              task.data = "aim";
            else if (cmd.task_mode == ControllerCommand::Task::small_buff)
              task.data = "small_buff";
            else if (cmd.task_mode == ControllerCommand::Task::large_buff)
              task.data = "large_buff";
            // 保底是自瞄
            else
              task.data = "aim";
            task_pub_->publish(task); //发布给视觉节点
  }
   void InfantryProtocol::setParam(const rclcpp::Parameter & param)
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
            get_logger(), *get_clock(), 1000,
            "%s parameter service not ready, skipping detect_color set", detector_name);
          return;
        }

        if (
          future.valid() &&
          future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
          return;
        }

        RCLCPP_INFO(
          get_logger(), "Setting %s detect_color to %ld...", detector_name, param.as_int());
        future = client->set_parameters(
        {param}, [this, param, detector_name, request_color, request_version, synced](
                  const ResultFuturePtr & results) {
          for (const auto & result : results.get()) {
            if (!result.successful) {
              RCLCPP_ERROR(
                get_logger(), "Failed to set %s detect_color: %s", detector_name,
                result.reason.c_str());
              return;
            }
          }
          RCLCPP_INFO(
            get_logger(), "Successfully set %s detect_color to %ld!", detector_name,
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
  void InfantryProtocol::resetTracker()
  {
    if (!reset_tracker_client_->service_is_ready()) {
      RCLCPP_WARN(get_logger(), "Service not ready, skipping tracker reset");
      return;
    }

    auto request = std::make_shared<std_srvs::srv::Trigger::Request>();
    reset_tracker_client_->async_send_request(request);
    RCLCPP_INFO(get_logger(), "Reset tracker!");
  }
  void InfantryProtocol::changeTarget()
  {
    if (!change_target_client_->service_is_ready()) {
      RCLCPP_WARN(get_logger(), "Service not ready, skipping target change");
      return;
    }

    auto request = std::make_shared<std_srvs::srv::Trigger::Request>();
    change_target_client_->async_send_request(request);
    RCLCPP_INFO(get_logger(), "Change target!");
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