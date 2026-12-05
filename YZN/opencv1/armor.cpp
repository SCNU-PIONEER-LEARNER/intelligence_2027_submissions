#include <iostream>
#include <opencv2/opencv.hpp>
#include <cmath>
using namespace cv;
using namespace std;

int main()
{
    VideoCapture cap("armor.avi");
    if (!cap.isOpened())
    {
        cout << "视频打开失败！" << endl;
        return -1;
    }

    namedWindow("原图", WINDOW_NORMAL);
    Mat frame;

    // 卡尔曼滤波 [cx,cy,vx,vy]
    KalmanFilter kf(4, 2, 0, CV_32F);
    kf.transitionMatrix = (Mat_<float>(4, 4) <<
        1, 0, 1, 0,
        0, 1, 0, 1,
        0, 0, 1, 0,
        0, 0, 0, 1);
    setIdentity(kf.measurementMatrix);
    setIdentity(kf.processNoiseCov, Scalar::all(1e-4));
    setIdentity(kf.measurementNoiseCov, Scalar::all(1e-2));
    setIdentity(kf.errorCovPost, Scalar::all(1));

    Mat state(4, 1, CV_32F);
    Mat measurement(2, 1, CV_32F);

    bool kfInit = false;
    int lostCnt = 0;
    const int maxLost = 25;
    Rect lastArmorRect;
    bool hasLastRect = false;

    while (cap.read(frame))
    {
        Mat mask;
        // BGR 黑色阈值：提取黑色装甲底板，适配你图里黑色方块
        inRange(frame, Scalar(0,0,0), Scalar(85,85,85), mask);

        // 形态学操作，把黑色区域孔洞（白色数字4）填充，合并成一整块黑块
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
            // 装甲方块比例约束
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
                state.at<float>(0) = cx;
                state.at<float>(1) = cy;
                state.at<float>(2) = 0;
                state.at<float>(3) = 0;
                kf.statePost = state;
                kfInit = true;
            }
            else
            {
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
            cout << "Armor Center: " << smoothCx << " , " << smoothCy << endl;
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
                cout << "【预测追踪】 Center: " << pcx << " , " << pcy << endl;
            }
            else
            {
                kfInit = false;
                lostCnt = 0;
                hasLastRect = false;
            }
        }

        imshow("原图", frame);
        int key = waitKey(20);
        if(key == 'q') break;
    }
    cap.release();
    destroyAllWindows();
    return 0;
}
