#ifndef RM_SERIAL_DRIVER__INFANTRY_PROTOCOL_HPP_
#define RM_SERIAL_DRIVER__INFANTRY_PROTOCOL_HPP_
#include "auto_aim_interfaces/msg/gimbal_cmd.hpp"
#include "rm_serial_driver/packet_codec.hpp"
#include <memory> 
#include <atomic> 
#include <future>
#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/float32.hpp>
#include <std_msgs/msg/string.hpp>
#include "std_srvs/srv/trigger.hpp"
#include "tf2_ros/transform_broadcaster.h"
#include "rm_serial_driver/protocol.hpp"
#include "auto_aim_interfaces/msg/time_info.hpp"
#include <vector>
#include <cstdint>
namespace rm_serial_driver
{
    class InfantryProtocol:public Protocol
    { 
        public:
        InfantryProtocol(rclcpp::Node * node);
        ~InfantryProtocol() {};
        void receiveTopic(const uint8_t * data, size_t len) override;
        std::vector<uint8_t> sendArmorData(const auto_aim_interfaces::msg::GimbalCmd::ConstSharedPtr msg)override;
        std::vector<uint8_t> sendBuffData(const auto_aim_interfaces::msg::GimbalCmd::ConstSharedPtr msg)override;
        private:
        void onReceivePacket(const ControllerCommand & packet);
        std::unique_ptr<ControllerPublisher> publisher_;
        std::unique_ptr<GimbalTfPublisher> tf_publisher_;
        //颜色同步的处理逻辑抽出来放一个文件
        std::unique_ptr<ColorSync> color_sync_;
        //目标转换的抽离出来放一个文件
        std::unique_ptr<ControllerTask> controller_task_;
        bool is_open_fire_control_{true};
    };    
}
#endif 