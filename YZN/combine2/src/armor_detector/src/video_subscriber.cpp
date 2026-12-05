#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <cv_bridge/cv_bridge.hpp>
#include <opencv2/opencv.hpp>
#include <cmath>
using namespace cv;
using namespace std;

class VideoSubscriber : public rclcpp::Node
{
public:
  VideoSubscriber() : Node("video_subscriber")
  {
    sub_ = this->create_subscription<sensor_msgs::msg::Image>(
      "/image_raw",
      10,
      bind(&VideoSubscriber::img_callback, this, placeholders::_1)
    );
    RCLCPP_INFO(this->get_logger(), "装甲订阅节点启动，等待图像");

    // ========== 初始化卡尔曼滤波（直接复制你的参数） ==========
    kf = KalmanFilter(4, 2, 0, CV_32F);
    kf.transitionMatrix = (Mat_<float>(4, 4) <<
        1, 0, 1, 0,
        0, 1, 0, 1,
        0, 0, 1, 0,
        0, 0, 0, 1);
    setIdentity(kf.measurementMatrix);
    setIdentity(kf.processNoiseCov, Scalar::all(1e-4));
    setIdentity(kf.measurementNoiseCov, Scalar::all(1e-2));
    setIdentity(kf.errorCovPost, Scalar::all(1));

    kfInit = false;
    lostCnt = 0;
    maxLost = 25;
    hasLastRect = false;
  }

private:
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr sub_;
  KalmanFilter kf;
  bool kfInit;
  int lostCnt;
  int maxLost;
  Rect lastArmorRect;
  bool hasLastRect;

  void img_callback(const sensor_msgs::msg::Image::SharedPtr msg)
  {
    cv_bridge::CvImagePtr cv_ptr;
    try
    {
      cv_ptr = cv_bridge::toCvCopy(msg, sensor_msgs::image_encodings::BGR8);
    }
    catch (cv_bridge::Exception &e)
    {
      RCLCPP_ERROR(this->get_logger(), "cv_bridge error: %s", e.what());
      return;
    }

    Mat frame = cv_ptr->image;
    Mat mask;
    inRange(frame, Scalar(0,0,0), Scalar(85,85,85), mask);

    Mat kernel = getStructuringElement(MORPH_RECT, Size(5,5));
    morphologyEx(mask, mask, MORPH_CLOSE, kernel);

    vector<vector<Point>> contours;
    vector<Vec4i> hierarchy;
    findContours(mask, contours, hierarchy, RETR_EXTERNAL, CHAIN_APPROX_SIMPLE);

    float maxArea = 0;
    Rect armorRect;
    bool foundArmor = false;

    for (auto &cont : contours)
    {
      float area = contourArea(cont);
      if (area < 400) continue;

      Rect r = boundingRect(cont);
      float ratio = (float)r.width / r.height;
      if (ratio <0.6 || ratio >1.8) continue;

      if (area > maxArea)
      {
        maxArea = area;
        armorRect = r;
        foundArmor = true;
      }
    }

    Mat pred = kf.predict();
    float predCx = pred.at<float>(0);
    float predCy = pred.at<float>(1);
    Rect finalRect;

    if (foundArmor)
    {
      lostCnt = 0;
      float cx = armorRect.x + armorRect.width / 2.0f;
      float cy = armorRect.y + armorRect.height / 2.0f;

      if (!kfInit)
      {
        Mat state(4, 1, CV_32F);
        state.at<float>(0) = cx;
        state.at<float>(1) = cy;
        state.at<float>(2) = 0;
        state.at<float>(3) = 0;
        kf.statePost = state;
        kfInit = true;
      }
      else
      {
        Mat measurement(2, 1, CV_32F);
        measurement.at<float>(0) = cx;
        measurement.at<float>(1) = cy;
        kf.correct(measurement);
      }

      float smoothCx = kf.statePost.at<float>(0);
      float smoothCy = kf.statePost.at<float>(1);
      float w = armorRect.width;
      float h = armorRect.height;

      finalRect.x = (int)(smoothCx - w / 2);
      finalRect.y = (int)(smoothCy - h / 2);
      finalRect.width = (int)w;
      finalRect.height = (int)h;

      lastArmorRect = finalRect;
      hasLastRect = true;

      rectangle(frame, finalRect, Scalar(0,0,255), 2);
      line(frame, Point(smoothCx -10, smoothCy), Point(smoothCx+10, smoothCy), Scalar(0,255,0),2);
      line(frame, Point(smoothCx, smoothCy -10), Point(smoothCx, smoothCy+10), Scalar(0,255,0),2);
      RCLCPP_INFO(this->get_logger(), "Armor Center: %.2f , %.2f", smoothCx, smoothCy);
    }
    else
    {
      lostCnt++;
      if (kfInit && lostCnt <= maxLost && hasLastRect)
      {
        float pcx = predCx;
        float pcy = predCy;
        float w = lastArmorRect.width;
        float h = lastArmorRect.height;
        finalRect.x = (int)(pcx - w / 2);
        finalRect.y = (int)(pcy - h / 2);
        finalRect.width = (int)w;
        finalRect.height = (int)h;

        rectangle(frame, finalRect, Scalar(0,0,255), 2);
        line(frame, Point(pcx -10, pcy), Point(pcx+10, pcy), Scalar(0,255,0),2);
        line(frame, Point(pcx, pcy -10), Point(pcx, pcy+10), Scalar(0,255,0),2);
        RCLCPP_INFO(this->get_logger(), "【预测追踪】 Center: %.2f , %.2f", pcx, pcy);
      }
      else
      {
        kfInit = false;
        lostCnt = 0;
        hasLastRect = false;
      }
    }

    imshow("Armor Viewer", frame);
    waitKey(1);
  }
};

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  auto node = make_shared<VideoSubscriber>();
  rclcpp::spin(node);
  rclcpp::shutdown();
  destroyAllWindows();
  return 0;
}
