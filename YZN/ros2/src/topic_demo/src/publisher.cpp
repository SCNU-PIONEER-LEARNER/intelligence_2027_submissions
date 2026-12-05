// 引入ROS2 C++核心头文件
#include "rclcpp/rclcpp.hpp"
// std_msgs里的字符串消息头文件
#include "std_msgs/msg/string.hpp"

// 使用std命名空间，简化代码
using namespace std;

// 定义发布者类，继承ROS2的Node节点基类
class StringPublisher : public rclcpp::Node
{
public:
    // 构造函数：节点名字叫string_publisher
    StringPublisher() : Node("string_publisher")
    {
        // 创建发布器，发布<std_msgs::msg::String>类型消息
        // 话题名：/chatter，队列大小10
        publisher_ = this->create_publisher<std_msgs::msg::String>("/chatter", 10);

        // 创建定时器，500ms触发一次回调（2Hz）
        double timer_period_ = 0.5;
        timer_ = this->create_wall_timer(
            chrono::duration<double>(timer_period_),
            bind(&StringPublisher::timer_callback, this)
        );
        // 打印日志，提示节点启动成功
        RCLCPP_INFO(this->get_logger(), "发布节点已启动，话题：/chatter");
    }

private:
    // 定时器回调函数，定时执行
    void timer_callback()
    {
        // 实例化字符串消息对象
        auto msg = std_msgs::msg::String();
        // 给消息data字段赋值
        msg.data = "Hello ROS2! This is string message.";
        // 发布消息
        publisher_->publish(msg);
        // 打印日志，输出本次发送内容
        RCLCPP_INFO(this->get_logger(), "发布：%s", msg.data.c_str());
    }

    // 发布器智能指针
    rclcpp::Publisher<std_msgs::msg::String>::SharedPtr publisher_;
    // 定时器智能指针
    rclcpp::TimerBase::SharedPtr timer_;
};

// main入口函数
int main(int argc, char * argv[])
{
    // 初始化ROS2环境
    rclcpp::init(argc, argv);
    // 创建节点实例，spin让节点持续运行，处理回调
    rclcpp::spin(make_shared<StringPublisher>());
    // 关闭ROS2
    rclcpp::shutdown();
    return 0;
}
