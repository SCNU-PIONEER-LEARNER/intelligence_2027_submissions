// ROS2 C++核心头文件
#include "rclcpp/rclcpp.hpp"
// 字符串消息头文件
#include "std_msgs/msg/string.hpp"

using namespace std;

// 订阅节点类，继承Node
class StringSubscriber : public rclcpp::Node
{
public:
    // 构造函数，节点名string_subscriber
    StringSubscriber() : Node("string_subscriber")
    {
        // 创建订阅器，订阅 /chatter 话题，消息类型String，队列10
        // 收到消息就调用回调函数callback_func
        subscription_ = this->create_subscription<std_msgs::msg::String>(
            "/chatter",
            10,
            bind(&StringSubscriber::callback_func, this, placeholders::_1)
        );
        RCLCPP_INFO(this->get_logger(), "订阅节点已启动，监听 /chatter");
    }

private:
    // 消息回调函数，参数是收到的消息共享指针
    void callback_func(const std_msgs::msg::String::SharedPtr msg) const
    {
        // 打印收到的字符串
        RCLCPP_INFO(this->get_logger(), "订阅收到：%s", msg->data.c_str());
    }
    // 订阅器智能指针
    rclcpp::Subscription<std_msgs::msg::String>::SharedPtr subscription_;
};

int main(int argc, char * argv[])
{
    // 初始化ros2
    rclcpp::init(argc, argv);
    // 节点运行
    rclcpp::spin(make_shared<StringSubscriber>());
    // 退出
    rclcpp::shutdown();
    return 0;
}
