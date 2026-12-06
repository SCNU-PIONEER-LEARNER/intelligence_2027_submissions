// Copyright (c) 2022 ChenJun
// Licensed under the Apache-2.0 License.

#ifndef LINK_DRIVER__LINK_DRIVER_HPP_
#define LINK_DRIVER__LINK_DRIVER_HPP_

#include <tf2_ros/transform_broadcaster.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <geometry_msgs/msg/transform_stamped.hpp>
#include <rclcpp/publisher.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp/subscription.hpp>
#include <serial_driver/serial_driver.hpp>
#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/float32.hpp>
#include <std_msgs/msg/float64.hpp>
#include <std_msgs/msg/string.hpp>
#include <std_msgs/msg/u_int8_multi_array.hpp>
#include <std_srvs/srv/trigger.hpp>

#include "aim_iface/msg/servo_cmd.hpp"
#include "aim_iface/msg/stamp_info.hpp"
#include "link_driver/frame.hpp"
#include "aim_util/alive_pulse.hpp"

namespace link_driver
{
// 接收包的字段视图：每个结构体只包含一个职责所需的字段，
// 处理函数只依赖这些视图，不依赖 ReceivePacket 的整体布局
struct DetectColorField
{
  uint8_t color;
};

struct TrackerCommandField
{
  bool reset;
  bool change;
};

struct TaskModeField
{
  uint8_t mode;
};

struct BulletSpeedField
{
  float speed;
};

struct PlayStateField
{
  bool is_play;
};

struct GimbalStateField
{
  float roll;
  float pitch;
  float yaw;
};

class LinkNode : public rclcpp::Node
{
public:
  explicit LinkNode(const rclcpp::NodeOptions & options);

  ~LinkNode() override;

private:
  aim_util::HeartBeatPublisher::SharedPtr heartbeat_;

  void getParams();

  void receiveData();

  // 收包与校验：读一帧并做 CRC 校验，失败时已打印日志
  bool receivePacket(ReceivePacket & packet);

  // 虚拟下位机模式：订阅 /receive_packet，校验后走同一条分发链路
  void receiveVirtualFrame(const std_msgs::msg::UInt8MultiArray::ConstSharedPtr msg);

  // 全工程唯一读取 ReceivePacket 字段的地方
  void dispatchReceivePacket(const ReceivePacket & packet);

  // 各职责处理函数：只接收自己需要的字段视图
  void onDetectColor(const DetectColorField & field);
  void onTrackerCommand(const TrackerCommandField & field);
  void onTaskMode(const TaskModeField & field);
  void onBulletSpeed(const BulletSpeedField & field);
  void onPlayState(const PlayStateField & field);
  void onGimbalState(const GimbalStateField & field);

  void sendArmorData(const aim_iface::msg::ServoCmd::ConstSharedPtr msg);
  void sendBuffData(const aim_iface::msg::ServoCmd::ConstSharedPtr msg);

  // 下行帧出口：真机写串口，虚拟模式发布到 /send_packet
  void sendSerialPacket(const uint8_t * data, std::size_t len);
  void sendSerialPacket(const std::vector<uint8_t> & data);

  void reopenPort();

  void setParam(const rclcpp::Parameter & param);

  void resetTracker();

  void changeTarget();

  // 参数动态更新回调（缓存热路径参数，避免每帧 get_parameter）
  rcl_interfaces::msg::SetParametersResult onSetParameters(
    const std::vector<rclcpp::Parameter> & parameters);

  bool is_open_fire_control{true};
  bool use_virtual_low_board_{false};

  // Serial port
  std::unique_ptr<IoContext> owned_ctx_;
  std::string device_name_;
  std::unique_ptr<drivers::serial_driver::SerialPortConfig> device_config_;
  std::unique_ptr<drivers::serial_driver::SerialDriver> serial_driver_;
  // 收发共享串口时的互斥（receive 线程 + subscription 回调）
  std::mutex serial_mutex_;

  // 固定大小收包缓冲，避免每帧堆分配
  std::array<uint8_t, sizeof(ReceivePacket)> rx_buffer_{};
  // 复用 receive()/send() 所需的 vector，利用 capacity 避免反复分配
  std::vector<uint8_t> rx_header_buf_{1};
  std::vector<uint8_t> rx_payload_buf_;
  std::vector<uint8_t> tx_send_buf_;

  // Param clients to set detect_color
  using ResultFuturePtr = std::shared_future<std::vector<rcl_interfaces::msg::SetParametersResult>>;
  std::atomic_bool has_desired_detect_color_{false};
  std::atomic<uint8_t> desired_detect_color_{0};
  std::atomic_size_t detect_color_param_version_{0};
  std::atomic_bool armor_detect_color_synced_{false};
  std::atomic_bool buff_detect_color_synced_{false};
  rclcpp::AsyncParametersClient::SharedPtr armor_detector_param_client_;
  rclcpp::AsyncParametersClient::SharedPtr buff_detector_param_client_;
  ResultFuturePtr armor_set_param_future_;
  ResultFuturePtr buff_set_param_future_;

  // Service clients
  rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr reset_tracker_client_;
  rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr change_target_client_;

  // Broadcast tf from odom to gimbal_link
  // 热路径参数使用 atomic 缓存，避免每帧查参数服务器
  std::atomic<double> timestamp_offset_{0.0};
  std::atomic<double> yaw_to_pitch_distance_{0.0};
  std::unique_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster_;
  rclcpp::node_interfaces::OnSetParametersCallbackHandle::SharedPtr param_callback_handle_;

  rclcpp::Subscription<aim_iface::msg::ServoCmd>::SharedPtr aim_sub_;
  rclcpp::Subscription<aim_iface::msg::ServoCmd>::SharedPtr buff_sub_;

  // 虚拟下位机：收 /receive_packet，发 /send_packet
  rclcpp::Subscription<std_msgs::msg::UInt8MultiArray>::SharedPtr virtual_packet_sub_;
  rclcpp::Publisher<std_msgs::msg::UInt8MultiArray>::SharedPtr send_packet_pub_;

  // Publishers
  rclcpp::Publisher<std_msgs::msg::Float64>::SharedPtr latency_pub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr task_pub_;
  rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr bullet_speed_pub_;
  rclcpp::Publisher<aim_iface::msg::StampInfo>::SharedPtr aim_time_info_pub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr record_controller_pub_;
  rclcpp::Publisher<std_msgs::msg::Bool>::SharedPtr is_play_pub_;

  std::atomic_bool stopping_{false};
  std::thread receive_thread_;

  bool if_calib{false};  // 给标定节点用的，不用管
};
}  // namespace link_driver

#endif  // LINK_DRIVER__LINK_DRIVER_HPP_
