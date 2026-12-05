#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <cv_bridge/cv_bridge.h>
#include <opencv2/opencv.hpp>

using namespace rclcpp;
using namespace cv;
using namespace std;

// 视频发布节点类
class VideoPubNode : public Node
{
public:
    // 构造函数：节点初始化
    VideoPubNode() : Node("video_publisher")
    {
        // =========【这里改成你的视频绝对路径！！】=========
        video_path_ = "/home/yzn/armor_ws/src/armor_video/armor4.mp4";

        // 创建图像发布器，话题名 /image_raw，队列长度10
        pub_ = this->create_publisher<sensor_msgs::msg::Image>("/image_raw", 10);
        // 创建定时器，33ms一帧 ≈30fps
        timer_ = this->create_wall_timer(33ms, bind(&VideoPubNode::timer_cb, this));

        // 打开视频文件
        cap_.open(video_path_);
        if(!cap_.isOpened())
        {
            RCLCPP_ERROR(get_logger(), "视频打开失败！检查文件路径！");
        }
        RCLCPP_INFO(get_logger(), "✅视频发布器启动，支持循环播放");
    }

private:
    Publisher<sensor_msgs::msg::Image>::SharedPtr pub_;  // 发布器对象
    TimerBase::SharedPtr timer_;                         // 定时器
    VideoCapture cap_;                                   // OpenCV视频读取对象
    string video_path_;                                  // 视频文件路径

    // 定时器回调：每33ms执行一次，读取并发布一帧
    void timer_cb()
    {
        Mat frame;
        bool ret = cap_.read(frame);  // 读取一帧画面
        if(!ret)
        {
            // 读到视频末尾，释放并重新打开，实现循环播放
            RCLCPP_INFO(get_logger(), "视频播放结束，重新从头播放！");
            cap_.release();
            cap_.open(video_path_);
            return;
        }

        // OpenCV Mat 转为ROS图像消息，BGR8格式
        auto msg = cv_bridge::CvImage(std_msgs::msg::Header(), "bgr8", frame).toImageMsg();
        msg->header.stamp = this->get_clock()->now(); // 打上时间戳
        pub_->publish(*msg);  // 发布图像消息
    }
};

int main(int argc, char** argv)
{
    rclcpp::init(argc, argv);                  // 初始化ROS2
    auto node = make_shared<VideoPubNode>();   // 创建节点实例
    rclcpp::spin(node);                        // 持续运行节点，等待回调
    rclcpp::shutdown();                        // 关闭ROS2
    return 0;
}
