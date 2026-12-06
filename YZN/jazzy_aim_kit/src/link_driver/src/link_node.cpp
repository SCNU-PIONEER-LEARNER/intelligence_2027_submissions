// Copyright (c) 2022 ChenJun
// Licensed under the Apache-2.0 License.

#include "link_driver/link_node.hpp"

#include <tf2/LinearMath/Quaternion.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <rclcpp/logging.hpp>
#include <rclcpp/qos.hpp>
#include <rclcpp/utilities.hpp>
#include "link_driver/frame_crc.hpp"
#include "link_driver/frame.hpp"
#include <serial_driver/serial_driver.hpp>
#include <tf2_geometry_msgs/tf2_geometry_msgs.hpp>

namespace link_driver
{
namespace
{
constexpr uint8_t kRxHeader = 0x5A;
constexpr std::size_t kRxPacketSize = sizeof(ReceivePacket);
constexpr std::size_t kTxPacketSize = sizeof(SendPacket);
// 重连最大连续尝试次数，防止无限阻塞；之后仍会在下次异常时重试
constexpr int kMaxReopenAttempts = 5;
}  // namespace

LinkNode::LinkNode(const rclcpp::NodeOptions & options)
: Node("link_driver", options),
  owned_ctx_{new IoContext(2)},
  serial_driver_{new drivers::serial_driver::SerialDriver(*owned_ctx_)}
{
  RCLCPP_INFO(get_logger(), "Start LinkNode!");

  getParams();

  use_virtual_low_board_ = this->declare_parameter("use_virtual_low_board", false);

  // for debug
  is_open_fire_control = this->declare_parameter("is_open_fire_control", true);
  // TF broadcaster
  timestamp_offset_.store(this->declare_parameter("timestamp_offset", 0.0));
  yaw_to_pitch_distance_.store(this->declare_parameter("yaw_to_pitch_distance", 0.0));
  tf_broadcaster_ = std::make_unique<tf2_ros::TransformBroadcaster>(*this);

  // 热路径参数动态更新
  param_callback_handle_ = this->add_on_set_parameters_callback(
    std::bind(&LinkNode::onSetParameters, this, std::placeholders::_1));

  // Create Publisher
  task_pub_ = this->create_publisher<std_msgs::msg::String>("task_mode", 10);
  latency_pub_ = this->create_publisher<std_msgs::msg::Float64>("latency", 10);
  bullet_speed_pub_ = this->create_publisher<std_msgs::msg::Float32>("bullet_speed", 10);
  record_controller_pub_ = this->create_publisher<std_msgs::msg::String>("record_controller", 10);
  is_play_pub_ = this->create_publisher<std_msgs::msg::Bool>("is_play", 10);
  aim_time_info_pub_ =
    this->create_publisher<aim_iface::msg::StampInfo>("time_info/aim", 10);

  // Detect parameter clients
  armor_detector_param_client_ =
    std::make_shared<rclcpp::AsyncParametersClient>(this, "armor_detector");
  buff_detector_param_client_ =
    std::make_shared<rclcpp::AsyncParametersClient>(this, "buff_detector");

  // Tracker reset service client
  reset_tracker_client_ = this->create_client<std_srvs::srv::Trigger>("tracker/reset");

  // Target change service client
  change_target_client_ = this->create_client<std_srvs::srv::Trigger>("tracker/change");

  if (use_virtual_low_board_) {
    // 数据源来自虚拟下位机话题，不打开串口，也不起收包线程
    virtual_packet_sub_ = this->create_subscription<std_msgs::msg::UInt8MultiArray>(
      "/receive_packet", rclcpp::QoS(10).reliable(),
      std::bind(&LinkNode::receiveVirtualFrame, this, std::placeholders::_1));
    send_packet_pub_ = this->create_publisher<std_msgs::msg::UInt8MultiArray>("/send_packet", 10);
    RCLCPP_INFO(
      get_logger(),
      "Virtual low board mode: receiving '/receive_packet', publishing '/send_packet', "
      "serial port skipped");
  } else {
    try {
      serial_driver_->init_port(device_name_, *device_config_);
      if (!serial_driver_->port()->is_open()) {
        serial_driver_->port()->open();
        receive_thread_ = std::thread(&LinkNode::receiveData, this);
      }
    } catch (const std::exception & ex) {
      RCLCPP_ERROR(
        get_logger(), "Error creating serial port: %s - %s", device_name_.c_str(), ex.what());
      throw;
    }
  }

  // Create Subscription
  aim_sub_ = this->create_subscription<aim_iface::msg::ServoCmd>(
    "armor_planner/cmd_gimbal", rclcpp::SensorDataQoS(),
    std::bind(&LinkNode::sendArmorData, this, std::placeholders::_1));
  buff_sub_ = this->create_subscription<aim_iface::msg::ServoCmd>(
    "buff_tracker/cmd_gimbal", rclcpp::SensorDataQoS(),
    std::bind(&LinkNode::sendBuffData, this, std::placeholders::_1));
  heartbeat_ = aim_util::HeartBeatPublisher::create(this);
}

LinkNode::~LinkNode()
{
  // Close the blocking serial read before joining the worker thread.
  // The stop flag prevents the receive exception path from reopening the port
  // while the node is shutting down.
  stopping_.store(true);
  try {
    std::lock_guard<std::mutex> lock(serial_mutex_);
    if (serial_driver_ && serial_driver_->port() && serial_driver_->port()->is_open()) {
      serial_driver_->port()->close();
    }
  } catch (const std::exception & ex) {
    RCLCPP_WARN(get_logger(), "Error while closing serial port: %s", ex.what());
  }

  if (receive_thread_.joinable()) {
    receive_thread_.join();
  }

  if (owned_ctx_) {
    owned_ctx_->waitForExit();
  }
}

rcl_interfaces::msg::SetParametersResult LinkNode::onSetParameters(
  const std::vector<rclcpp::Parameter> & parameters)
{
  rcl_interfaces::msg::SetParametersResult result;
  result.successful = true;
  for (const auto & param : parameters) {
    if (param.get_name() == "timestamp_offset" &&
      param.get_type() == rclcpp::ParameterType::PARAMETER_DOUBLE)
    {
      timestamp_offset_.store(param.as_double());
    } else if (
      param.get_name() == "yaw_to_pitch_distance" &&
      param.get_type() == rclcpp::ParameterType::PARAMETER_DOUBLE)
    {
      yaw_to_pitch_distance_.store(param.as_double());
    }
  }
  return result;
}

void LinkNode::receiveData()
{
  ReceivePacket packet;

  while (rclcpp::ok() && !stopping_.load()) {
    try {
      if (!receivePacket(packet)) {
        if (stopping_.load()) {
          break;
        }
        continue;
      }
      dispatchReceivePacket(packet);
    } catch (const std::exception & ex) {
      if (stopping_.load() || !rclcpp::ok()) {
        break;
      }
      RCLCPP_ERROR_THROTTLE(
        get_logger(), *get_clock(), 1000, "Error while receiving data: %s", ex.what());
      reopenPort();
    }
  }
}

bool LinkNode::receivePacket(ReceivePacket & packet)
{
  // 复用成员 vector（保留 capacity），串口读加锁与发送互斥
  rx_header_buf_.resize(1);
  {
    std::lock_guard<std::mutex> lock(serial_mutex_);
    if (stopping_.load() || !serial_driver_ || !serial_driver_->port() ||
      !serial_driver_->port()->is_open())
    {
      return false;
    }
    serial_driver_->port()->receive(rx_header_buf_);
  }

  if (rx_header_buf_[0] != kRxHeader) {
    // 帧失同步：节流告警，丢弃当前字节继续搜头
    RCLCPP_WARN_THROTTLE(
      get_logger(), *get_clock(), 200, "Invalid header: %02X", rx_header_buf_[0]);
    return false;
  }

  // 读剩余 payload（不含已读 header）
  rx_payload_buf_.resize(kRxPacketSize - 1);
  {
    std::lock_guard<std::mutex> lock(serial_mutex_);
    if (stopping_.load() || !serial_driver_ || !serial_driver_->port() ||
      !serial_driver_->port()->is_open())
    {
      return false;
    }
    serial_driver_->port()->receive(rx_payload_buf_);
  }

  // 拼接到固定缓冲并反序列化
  rx_buffer_[0] = rx_header_buf_[0];
  std::memcpy(rx_buffer_.data() + 1, rx_payload_buf_.data(), rx_payload_buf_.size());

  if (!crc16::Verify_CRC16_Check_Sum(rx_buffer_.data(), static_cast<uint32_t>(kRxPacketSize))) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), 200, "CRC error!");
    return false;
  }

  packet = fromBytes(rx_buffer_.data(), kRxPacketSize);
  return true;
}

void LinkNode::receiveVirtualFrame(
  const std_msgs::msg::UInt8MultiArray::ConstSharedPtr msg)
{
  const auto & data = msg->data;
  if (data.size() != kRxPacketSize) {
    RCLCPP_WARN_THROTTLE(
      get_logger(), *get_clock(), 1000, "Virtual packet rejected: size=%zu, expected %zu",
      data.size(), kRxPacketSize);
    return;
  }

  if (data.front() != kRxHeader) {
    RCLCPP_WARN_THROTTLE(
      get_logger(), *get_clock(), 1000, "Virtual packet rejected: invalid header 0x%02X",
      data.front());
    return;
  }

  if (!crc16::Verify_CRC16_Check_Sum(data.data(), static_cast<uint32_t>(data.size()))) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), 1000, "Virtual packet CRC error!");
    return;
  }

  dispatchReceivePacket(fromBytes(data.data(), data.size()));
}

void LinkNode::dispatchReceivePacket(const ReceivePacket & packet)
{
  onDetectColor(DetectColorField{static_cast<uint8_t>(packet.detect_color)});
  onTrackerCommand(TrackerCommandField{packet.reset_tracker, packet.change_target});
  onTaskMode(TaskModeField{packet.task_mode});
  onBulletSpeed(BulletSpeedField{packet.bullet_speed});
  onPlayState(PlayStateField{packet.is_play != 0});
  onGimbalState(GimbalStateField{packet.roll, packet.pitch, packet.yaw});
}

void LinkNode::onDetectColor(const DetectColorField & field)
{
  if (
    !has_desired_detect_color_.load() ||
    field.color != desired_detect_color_.load())
  {
    desired_detect_color_.store(field.color);
    has_desired_detect_color_.store(true);
    detect_color_param_version_.fetch_add(1);
    armor_detect_color_synced_.store(false);
    buff_detect_color_synced_.store(false);
  }

  if (
    !armor_detect_color_synced_.load() ||
    !buff_detect_color_synced_.load())
  {
    setParam(rclcpp::Parameter("detect_color", static_cast<int>(field.color)));
  }
}

void LinkNode::onTrackerCommand(const TrackerCommandField & field)
{
  if (field.reset) {
    resetTracker();
  }

  if (field.change) {
    changeTarget();
  }
}

void LinkNode::onTaskMode(const TaskModeField & field)
{
  std_msgs::msg::String task;
  if (field.mode == 0) {
    task.data = "aim";
  } else if (field.mode == 1) {
    task.data = "small_buff";
  } else if (field.mode == 2) {
    task.data = "large_buff";
  } else {
    // 保底是自瞄
    task.data = "aim";
  }
  task_pub_->publish(task);
}

void LinkNode::onBulletSpeed(const BulletSpeedField & field)
{
  std_msgs::msg::Float32 bullet_speed;
  bullet_speed.data = field.speed;
  bullet_speed_pub_->publish(bullet_speed);
}

void LinkNode::onPlayState(const PlayStateField & field)
{
  std_msgs::msg::String record_controller;
  record_controller.data = field.is_play ? "start" : "stop";
  record_controller_pub_->publish(record_controller);

  std_msgs::msg::Bool is_play;
  is_play.data = field.is_play;
  is_play_pub_->publish(is_play);
}

void LinkNode::onGimbalState(const GimbalStateField & field)
{
  // 使用 atomic 缓存，避免每帧访问参数服务器
  const double timestamp_offset = timestamp_offset_.load(std::memory_order_relaxed);
  const double yaw_to_pitch_distance = yaw_to_pitch_distance_.load(std::memory_order_relaxed);

  geometry_msgs::msg::TransformStamped yaw_t;
  auto stamp = this->now() - rclcpp::Duration::from_seconds(timestamp_offset);

  // odom -> yaw_link: yaw axis rotation
  yaw_t.header.stamp = stamp;
  yaw_t.header.frame_id = "odom";
  yaw_t.child_frame_id = "yaw_link";
  yaw_t.transform.translation.x = 0.0;
  yaw_t.transform.translation.y = 0.0;
  yaw_t.transform.translation.z = 0.0;
  tf2::Quaternion q_yaw;
  q_yaw.setRPY(field.roll, 0.0, field.yaw);
  yaw_t.transform.rotation = tf2::toMsg(q_yaw);

  // yaw_link -> pitch_link: fixed axis offset + pitch axis rotation
  geometry_msgs::msg::TransformStamped pitch_t;
  pitch_t.header.stamp = stamp;
  pitch_t.header.frame_id = "yaw_link";
  pitch_t.child_frame_id = "pitch_link";
  pitch_t.transform.translation.x = -yaw_to_pitch_distance;
  pitch_t.transform.translation.y = 0.0;
  pitch_t.transform.translation.z = 0.0;
  tf2::Quaternion q_pitch;
  q_pitch.setRPY(0.0, field.pitch, 0.0);
  pitch_t.transform.rotation = tf2::toMsg(q_pitch);

  tf_broadcaster_->sendTransform(yaw_t);
  tf_broadcaster_->sendTransform(pitch_t);
}

void LinkNode::sendSerialPacket(const uint8_t * data, std::size_t len)
{
  if (data == nullptr || len == 0) {
    return;
  }

  if (use_virtual_low_board_) {
    std_msgs::msg::UInt8MultiArray message;
    message.data.assign(data, data + len);
    send_packet_pub_->publish(message);
    return;
  }

  std::lock_guard<std::mutex> lock(serial_mutex_);
  if (stopping_.load() || !serial_driver_ || !serial_driver_->port() ||
    !serial_driver_->port()->is_open())
  {
    return;
  }
  // serial_driver 的 send 接口需要 vector；复用成员缓冲保留 capacity
  tx_send_buf_.assign(data, data + len);
  serial_driver_->port()->send(tx_send_buf_);
}

void LinkNode::sendSerialPacket(const std::vector<uint8_t> & data)
{
  sendSerialPacket(data.data(), data.size());
}

void LinkNode::sendArmorData(const aim_iface::msg::ServoCmd::ConstSharedPtr msg)
{
  try {
    SendPacket packet{};
    packet.header = 0xA5;
    packet.control = msg->control;
    if (!is_open_fire_control) {
      packet.fire = 1;
    } else {
      packet.fire = msg->fire;
    }
    packet.yaw = msg->yaw;
    packet.yaw_vel = msg->yaw_vel;
    packet.yaw_acc = msg->yaw_acc;
    packet.pitch = msg->pitch;
    packet.pitch_vel = msg->pitch_vel;
    packet.pitch_acc = msg->pitch_acc;
    crc16::Append_CRC16_Check_Sum(reinterpret_cast<uint8_t *>(&packet), sizeof(packet));

    // 栈上固定缓冲，避免堆分配，也避免多订阅回调并发写成员缓冲
    std::array<uint8_t, kTxPacketSize> local_tx{};
    toBytes(packet, local_tx.data(), local_tx.size());
    sendSerialPacket(local_tx.data(), kTxPacketSize);

    if (msg->control) {
      std_msgs::msg::Float64 latency;
      latency.data = (this->now() - msg->header.stamp).seconds() * 1000.0;
      RCLCPP_DEBUG_STREAM(get_logger(), "Total latency: " << latency.data << "ms");
      latency_pub_->publish(latency);
    }
  } catch (const std::exception & ex) {
    RCLCPP_ERROR_THROTTLE(
      get_logger(), *get_clock(), 1000, "Error while sending data: %s", ex.what());
    reopenPort();
  }
}

void LinkNode::sendBuffData(const aim_iface::msg::ServoCmd::ConstSharedPtr msg)
{
  try {
    SendPacket packet{};
    packet.header = 0xA5;
    packet.control = msg->control;
    packet.fire = msg->fire;
    packet.yaw = msg->yaw;
    packet.pitch = -msg->pitch;
    packet.yaw_vel = 0.0f;
    packet.yaw_acc = 0.0f;
    packet.pitch_vel = 0.0f;
    packet.pitch_acc = 0.0f;
    crc16::Append_CRC16_Check_Sum(reinterpret_cast<uint8_t *>(&packet), sizeof(packet));

    std::array<uint8_t, kTxPacketSize> local_tx{};
    toBytes(packet, local_tx.data(), local_tx.size());
    sendSerialPacket(local_tx.data(), kTxPacketSize);

    if (msg->control) {
      std_msgs::msg::Float64 latency;
      latency.data = (this->now() - msg->header.stamp).seconds() * 1000.0;
      RCLCPP_DEBUG_STREAM(get_logger(), "Total latency: " << latency.data << "ms");
      latency_pub_->publish(latency);
    }
  } catch (const std::exception & ex) {
    RCLCPP_ERROR_THROTTLE(
      get_logger(), *get_clock(), 1000, "Error while sending data: %s", ex.what());
    reopenPort();
  }
}

void LinkNode::getParams()
{
  using FlowControl = drivers::serial_driver::FlowControl;
  using Parity = drivers::serial_driver::Parity;
  using StopBits = drivers::serial_driver::StopBits;

  uint32_t baud_rate{};
  auto fc = FlowControl::NONE;
  auto pt = Parity::NONE;
  auto sb = StopBits::ONE;

  try {
    device_name_ = declare_parameter<std::string>("device_name", "");
  } catch (rclcpp::ParameterTypeException & ex) {
    RCLCPP_ERROR(get_logger(), "The device name provided was invalid");
    throw;
  }

  try {
    baud_rate = declare_parameter<int>("baud_rate", 0);
  } catch (rclcpp::ParameterTypeException & ex) {
    RCLCPP_ERROR(get_logger(), "The baud_rate provided was invalid");
    throw;
  }

  try {
    const auto fc_string = declare_parameter<std::string>("flow_control", "");

    if (fc_string == "none") {
      fc = FlowControl::NONE;
    } else if (fc_string == "hardware") {
      fc = FlowControl::HARDWARE;
    } else if (fc_string == "software") {
      fc = FlowControl::SOFTWARE;
    } else {
      throw std::invalid_argument{
        "The flow_control parameter must be one of: none, software, or "
        "hardware."};
    }
  } catch (rclcpp::ParameterTypeException & ex) {
    RCLCPP_ERROR(get_logger(), "The flow_control provided was invalid");
    throw;
  }

  try {
    const auto pt_string = declare_parameter<std::string>("parity", "");

    if (pt_string == "none") {
      pt = Parity::NONE;
    } else if (pt_string == "odd") {
      pt = Parity::ODD;
    } else if (pt_string == "even") {
      pt = Parity::EVEN;
    } else {
      throw std::invalid_argument{"The parity parameter must be one of: none, odd, or even."};
    }
  } catch (rclcpp::ParameterTypeException & ex) {
    RCLCPP_ERROR(get_logger(), "The parity provided was invalid");
    throw;
  }

  try {
    const auto sb_string = declare_parameter<std::string>("stop_bits", "");

    if (sb_string == "1" || sb_string == "1.0") {
      sb = StopBits::ONE;
    } else if (sb_string == "1.5") {
      sb = StopBits::ONE_POINT_FIVE;
    } else if (sb_string == "2" || sb_string == "2.0") {
      sb = StopBits::TWO;
    } else {
      throw std::invalid_argument{"The stop_bits parameter must be one of: 1, 1.5, or 2."};
    }
  } catch (rclcpp::ParameterTypeException & ex) {
    RCLCPP_ERROR(get_logger(), "The stop_bits provided was invalid");
    throw;
  }

  // 参数表不会存在这个参数。使用calibrate.py启动是为true，其它情况为默认值false
  try {
    this->if_calib = this->declare_parameter<bool>("if_calib", false);
  } catch (rclcpp::ParameterTypeException & ex) {
    RCLCPP_ERROR(this->get_logger(), "The varience \"if_calib\" was invalid");
    throw;
  }

  device_config_ =
    std::make_unique<drivers::serial_driver::SerialPortConfig>(baud_rate, fc, pt, sb);
}

void LinkNode::reopenPort()
{
  if (stopping_.load() || !rclcpp::ok() || use_virtual_low_board_) {
    return;
  }

  // 迭代重连 + 指数退避，避免递归栈溢出与紧密重试打满 CPU
  int attempt = 0;
  while (!stopping_.load() && rclcpp::ok() && attempt < kMaxReopenAttempts) {
    RCLCPP_WARN(get_logger(), "Attempting to reopen port (try %d/%d)", attempt + 1, kMaxReopenAttempts);
    try {
      {
        std::lock_guard<std::mutex> lock(serial_mutex_);
        if (serial_driver_->port()->is_open()) {
          serial_driver_->port()->close();
        }
        serial_driver_->port()->open();
      }
      RCLCPP_INFO(get_logger(), "Successfully reopened port");
      return;
    } catch (const std::exception & ex) {
      RCLCPP_ERROR(
        get_logger(), "Error while reopening port: %s", ex.what());
      ++attempt;
      // 1s, 2s, 4s ... 上限 8s
      const auto backoff_ms = std::chrono::milliseconds(
        1000 * (1 << std::min(attempt - 1, 3)));
      rclcpp::sleep_for(backoff_ms);
    }
  }

  if (!stopping_.load() && rclcpp::ok()) {
    RCLCPP_ERROR(
      get_logger(),
      "Failed to reopen port after %d attempts; will retry on next I/O error",
      kMaxReopenAttempts);
  }
}

void LinkNode::setParam(const rclcpp::Parameter & param)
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
        if (this->if_calib) {
          return;  // 如果正在标定，跳过报错。不需要改参数，calibrate.py自动处理
        }
        RCLCPP_WARN_THROTTLE(
          get_logger(), *get_clock(), 1000,
          "%s parameter service not ready, skipping detect_color set", detector_name);
        return;
      }

      if (
        future.valid() &&
        future.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
      {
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
            request_color == desired_detect_color_.load())
          {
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

void LinkNode::resetTracker()
{
  if (!reset_tracker_client_->service_is_ready()) {
    RCLCPP_WARN_THROTTLE(
      get_logger(), *get_clock(), 1000, "Service not ready, skipping tracker reset");
    return;
  }

  auto request = std::make_shared<std_srvs::srv::Trigger::Request>();
  reset_tracker_client_->async_send_request(request);
  RCLCPP_INFO(get_logger(), "Reset tracker!");
}

void LinkNode::changeTarget()
{
  if (!change_target_client_->service_is_ready()) {
    RCLCPP_WARN_THROTTLE(
      get_logger(), *get_clock(), 1000, "Service not ready, skipping target change");
    return;
  }

  auto request = std::make_shared<std_srvs::srv::Trigger::Request>();
  change_target_client_->async_send_request(request);
  RCLCPP_INFO(get_logger(), "Change target!");
}

}  // namespace link_driver

#include "rclcpp_components/register_node_macro.hpp"

// Register the component with class_loader.
// This acts as a sort of entry point, allowing the component to be discoverable
// when its library is being loaded into a running process.
RCLCPP_COMPONENTS_REGISTER_NODE(link_driver::LinkNode)
