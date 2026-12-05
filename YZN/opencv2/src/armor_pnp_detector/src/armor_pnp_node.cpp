#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <cv_bridge/cv_bridge.hpp>
#include <opencv2/opencv.hpp>
#include <vector>

using namespace std;
using namespace cv;

// 装甲识别PnP节点
class ArmorPnpNode : public rclcpp::Node
{
public:
    ArmorPnpNode() : Node("armor_pnp_node")
    {
        // 创建图像订阅器，订阅 /image_raw 话题
        image_sub_ = this->create_subscription<sensor_msgs::msg::Image>(
            "/image_raw",
            10,
            std::bind(&ArmorPnpNode::image_callback, this, std::placeholders::_1)
        );
        RCLCPP_INFO(this->get_logger(), "✅装甲识别节点启动，灰度阈值提取灯条");
    }

private:
    rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_sub_;

    // 图像回调函数：收到图像消息自动执行
    void image_callback(const sensor_msgs::msg::Image::SharedPtr msg)
    {
        cv_bridge::CvImagePtr cv_ptr;
        try
        {
            // ROS图像消息转为OpenCV BGR格式矩阵
            cv_ptr = cv_bridge::toCvCopy(msg, sensor_msgs::image_encodings::BGR8);
        }
        catch (cv_bridge::Exception & e)
        {
            RCLCPP_ERROR(this->get_logger(), "cv_bridge转换失败: %s", e.what());
            return;
        }

        Mat src = cv_ptr->image;
        Mat gray, mask;
        // 彩色图转灰度图，依靠亮度提取高光装甲灯条
        cvtColor(src, gray, COLOR_BGR2GRAY);
        threshold(gray, mask, 190, 255, THRESH_BINARY);

        // 形态学操作，去噪
        Mat kernel = getStructuringElement(MORPH_RECT, Size(3,6));
        morphologyEx(mask, mask, MORPH_CLOSE, kernel);
        morphologyEx(mask, mask, MORPH_OPEN, kernel);

        // 寻找所有轮廓
        vector<vector<Point>> contours;
        vector<Vec4i> hierarchy;
        findContours(mask, contours, hierarchy, RETR_EXTERNAL, CHAIN_APPROX_SIMPLE);
        vector<RotatedRect> light_bars;

        // 筛选符合长宽比的灯条轮廓
        for (auto & cnt : contours)
        {
            double area = contourArea(cnt);
            if(area < 30) continue;

            RotatedRect rect = minAreaRect(cnt);
            Size2f s = rect.size;
            float w = s.width;
            float h = s.height;
            float ratio = max(w, h) / min(w, h);
            if(ratio > 2.2)
            {
                light_bars.push_back(rect);
                // 绘制蓝色灯条框
                Point2f pts[4];
                rect.points(pts);
                for(int i=0; i<4; i++)
                {
                    line(src, pts[i], pts[(i+1)%4], Scalar(255,0,0),2);
                }
            }
        }

        // 找到至少两根灯条，配对平行灯条做PnP解算
        if(light_bars.size() >= 2)
        {
            RotatedRect bar1 = light_bars[0];
            RotatedRect bar2 = light_bars[1];

            // 角度校验：两根灯条倾斜角度接近，判定为一对装甲
            float angle1 = bar1.angle;
            float angle2 = bar2.angle;
            float angle_diff = fabs(angle1 - angle2);
            if(angle_diff > 15)
            {
                // 两根灯条角度差太大，不是装甲，跳过本次PnP
                imshow("ArmorPnpResult", src);
                imshow("mask", mask);
                waitKey(1);
                return;
            }

            Point2f p1[4], p2[4];
            bar1.points(p1);
            bar2.points(p2);

            vector<Point2f> img_points;
            img_points.push_back(p1[0]);
            img_points.push_back(p1[2]);
            img_points.push_back(p2[0]);
            img_points.push_back(p2[2]);

            // 装甲板世界坐标(单位m)
            vector<Point3f> world_points = {
                Point3f(-0.02, -0.02, 0),
                Point3f(-0.02,  0.02, 0),
                Point3f( 0.02, -0.02, 0),
                Point3f( 0.02,  0.02, 0),
            };

            // 相机内参
            Mat camera_matrix = (Mat_<double>(3,3) <<
                600, 0, 320,
                0, 600, 240,
                0, 0, 1
            );
            Mat dist_coeffs = Mat::zeros(5,1,CV_64F);
            Mat rvec, tvec;

            bool success = solvePnP(world_points, img_points, camera_matrix, dist_coeffs, rvec, tvec);
            if(success)
            {
                double distance = norm(tvec);
                RCLCPP_INFO(this->get_logger(), "装甲距离: %.2f m", distance);
                // 绘制绿色装甲框
                for(int i=0; i<4; i++)
                {
                    line(src, img_points[i], img_points[(i+1)%4], Scalar(0,255,0),2);
                }
                // 在画面左上角打印距离文字，直观查看
                putText(src, cv::format("Distance: %.2f m", distance), Point(20,40),
                        FONT_HERSHEY_SIMPLEX, 1, Scalar(0,255,0),2);
            }
        }

        imshow("ArmorPnpResult", src);
        imshow("mask", mask);
        waitKey(1);
    }
};

int main(int argc, char ** argv)
{
    rclcpp::init(argc, argv);
    auto node = std::make_shared<ArmorPnpNode>();
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
    
