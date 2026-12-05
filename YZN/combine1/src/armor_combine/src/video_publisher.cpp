#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"
#include "cv_bridge/cv_bridge.hpp"
#include <opencv2/opencv.hpp>

using namespace cv;
using namespace std;

class VideoPubNode : public rclcpp::Node
{
public:
    VideoPubNode() : Node("video_publisher")
    {
        pub_ = this->create_publisher<sensor_msgs::msg::Image>("/video_image", 10);
        timer_ = this->create_wall_timer(33ms, bind(&VideoPubNode::timer_cb, this));
        cap.open("armor.avi");
        if (!cap.isOpened())
        {
            RCLCPP_ERROR(this->get_logger(), "无法打开 armor.avi！放到 ~/combine 工作空间根目录");
        }
    }

private:
    rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr pub_;
    rclcpp::TimerBase::SharedPtr timer_;
    VideoCapture cap;
    Mat frame;

    void timer_cb()
    {
        if (!cap.read(frame))
        {
            RCLCPP_INFO(this->get_logger(), "视频播放结束");
            return;
        }
        cv_bridge::CvImage cv_img;
        cv_img.encoding = sensor_msgs::image_encodings::BGR8;
        cv_img.image = frame;
        auto img_msg = cv_img.toImageMsg();
        pub_->publish(*img_msg);
    }
};

int main(int argc, char** argv)
{
    rclcpp::init(argc, argv);
    rclcpp::spin(make_shared<VideoPubNode>());
    rclcpp::shutdown();
    return 0;
}
