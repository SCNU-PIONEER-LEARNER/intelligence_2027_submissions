#include "aim_util/math_core.hpp"

#include <rclcpp/logging.hpp> // 日志

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <opencv2/core.hpp>  // CV_PI

namespace aim_util
{
double limit_rad(double angle)
{
  // Preserve the documented interval (-pi, pi] while avoiding an unbounded
  // loop for very large angles. Non-finite inputs pass through unchanged.
  if (!std::isfinite(angle)) {
    return angle;
  }
  angle = std::remainder(angle, 2.0 * CV_PI);
  return angle <= -CV_PI ? angle + 2.0 * CV_PI : angle;
}

Eigen::Vector3d eulers(Eigen::Quaterniond q, int axis0, int axis1, int axis2, bool extrinsic)
{
  if (axis0 < 0 || axis0 > 2 || axis1 < 0 || axis1 > 2 || axis2 < 0 || axis2 > 2) {
    throw std::invalid_argument("Euler axis indices must be 0 (x), 1 (y), or 2 (z)");
  }
  if (!q.coeffs().allFinite() || q.squaredNorm() <= 1e-24) {
    return Eigen::Vector3d::Zero();
  }
  q.normalize();
  if (!extrinsic) std::swap(axis0, axis2);

  auto i = axis0, j = axis1, k = axis2;
  auto is_proper = (i == k);
  if (is_proper) k = 3 - i - j;
  auto sign = (i - j) * (j - k) * (k - i) / 2;

  double a, b, c, d;
  Eigen::Vector4d xyzw = q.coeffs();
  if (is_proper) {
    a = xyzw[3];
    b = xyzw[i];
    c = xyzw[j];
    d = xyzw[k] * sign;
  } else {
    a = xyzw[3] - xyzw[j];
    b = xyzw[i] + xyzw[k] * sign;
    c = xyzw[j] + xyzw[3];
    d = xyzw[k] * sign - xyzw[i];
  }

  Eigen::Vector3d eulers;
  const double n2 = a * a + b * b + c * c + d * d;
  if (n2 <= 1e-24) {
    return Eigen::Vector3d::Zero();
  }
  const double cosine_argument = std::clamp(2.0 * (a * a + b * b) / n2 - 1.0, -1.0, 1.0);
  eulers[1] = std::acos(cosine_argument);

  auto half_sum = std::atan2(b, a);
  auto half_diff = std::atan2(-d, c);

  auto eps = 1e-7;
  auto safe1 = std::abs(eulers[1]) >= eps;
  auto safe2 = std::abs(eulers[1] - CV_PI) >= eps;
  auto safe = safe1 && safe2;
  if (safe) {
    eulers[0] = half_sum + half_diff;
    eulers[2] = half_sum - half_diff;
  } else {
    if (!extrinsic) {
      eulers[0] = 0;
      if (!safe1) eulers[2] = 2 * half_sum;
      if (!safe2) eulers[2] = -2 * half_diff;
    } else {
      eulers[2] = 0;
      if (!safe1) eulers[0] = 2 * half_sum;
      if (!safe2) eulers[0] = 2 * half_diff;
    }
  }

  for (int i = 0; i < 3; i++) eulers[i] = limit_rad(eulers[i]);

  if (!is_proper) {
    eulers[2] *= sign;
    eulers[1] -= CV_PI / 2;
  }

  if (!extrinsic) std::swap(eulers[0], eulers[2]);

  return eulers;
}

Eigen::Vector3d eulers(Eigen::Matrix3d R, int axis0, int axis1, int axis2, bool extrinsic)
{
  Eigen::Quaterniond q(R);
  return eulers(q, axis0, axis1, axis2, extrinsic);
}

Eigen::Matrix3d rotation_matrix(const Eigen::Vector3d & ypr)
{
  double roll = ypr[2];
  double pitch = ypr[1];
  double yaw = ypr[0];
  double cos_yaw = cos(yaw);
  double sin_yaw = sin(yaw);
  double cos_pitch = cos(pitch);
  double sin_pitch = sin(pitch);
  double cos_roll = cos(roll);
  double sin_roll = sin(roll);
  // clang-format off
    Eigen::Matrix3d R{
      {cos_yaw * cos_pitch, cos_yaw * sin_pitch * sin_roll - sin_yaw * cos_roll, cos_yaw * sin_pitch * cos_roll + sin_yaw * sin_roll},
      {sin_yaw * cos_pitch, sin_yaw * sin_pitch * sin_roll + cos_yaw * cos_roll, sin_yaw * sin_pitch * cos_roll - cos_yaw * sin_roll},
      {         -sin_pitch,                                cos_pitch * sin_roll,                                cos_pitch * cos_roll}
    };
  // clang-format on
  return R;
}

Eigen::Vector3d xyz2ypd(const Eigen::Vector3d & xyz)
{
  const double x = xyz[0];
  const double y = xyz[1];
  const double z = xyz[2];
  const double horizontal_distance = std::hypot(x, y);
  const double yaw = std::atan2(y, x);
  const double pitch = std::atan2(z, horizontal_distance);
  const double distance = std::hypot(horizontal_distance, z);
  return {yaw, pitch, distance};
}

Eigen::Matrix3d xyz2ypd_jacobian(const Eigen::Vector3d & xyz)
{
  const double x = xyz[0];
  const double y = xyz[1];
  const double z = xyz[2];
  const double xy2 = x * x + y * y;
  const double xy = std::sqrt(xy2);
  const double d2 = xy2 + z * z;
  const double d = std::sqrt(d2);

  Eigen::Matrix3d J = Eigen::Matrix3d::Zero();
  if (xy2 <= 1e-12 || d2 <= 1e-12) {
    return J;
  }

  J(0, 0) = -y / xy2;
  J(0, 1) = x / xy2;

  J(1, 0) = -(x * z) / (d2 * xy);
  J(1, 1) = -(y * z) / (d2 * xy);
  J(1, 2) = xy / d2;

  J(2, 0) = x / d;
  J(2, 1) = y / d;
  J(2, 2) = z / d;
  return J;
}

Eigen::Vector3d ypd2xyz(const Eigen::Vector3d & ypd)
{
  auto yaw = ypd[0], pitch = ypd[1], distance = ypd[2];
  auto x = distance * std::cos(pitch) * std::cos(yaw);
  auto y = distance * std::cos(pitch) * std::sin(yaw);
  auto z = distance * std::sin(pitch);
  return {x, y, z};
}

Eigen::MatrixXd ypd2xyz_jacobian(const Eigen::Vector3d & ypd)
{
  auto yaw = ypd[0], pitch = ypd[1], distance = ypd[2];
  double cos_yaw = std::cos(yaw);
  double sin_yaw = std::sin(yaw);
  double cos_pitch = std::cos(pitch);
  double sin_pitch = std::sin(pitch);

  auto dx_dyaw = distance * cos_pitch * -sin_yaw;
  auto dy_dyaw = distance * cos_pitch * cos_yaw;
  auto dz_dyaw = 0.0;

  auto dx_dpitch = distance * -sin_pitch * cos_yaw;
  auto dy_dpitch = distance * -sin_pitch * sin_yaw;
  auto dz_dpitch = distance * cos_pitch;

  auto dx_ddistance = cos_pitch * cos_yaw;
  auto dy_ddistance = cos_pitch * sin_yaw;
  auto dz_ddistance = sin_pitch;

  // clang-format off
  Eigen::MatrixXd J{
    {dx_dyaw, dx_dpitch, dx_ddistance},
    {dy_dyaw, dy_dpitch, dy_ddistance},
    {dz_dyaw, dz_dpitch, dz_ddistance}
  };
  // clang-format on

  return J;
}

double delta_time(
  const std::chrono::steady_clock::time_point & a, const std::chrono::steady_clock::time_point & b)
{
  std::chrono::duration<double> c = a - b;
  return c.count();
}

double get_abs_angle(const Eigen::Vector2d & vec1, const Eigen::Vector2d & vec2)
{
  // atan2(cross, dot) is well-conditioned near 0 and pi and avoids acos
  // domain errors caused by floating-point round-off.
  const double norm1 = vec1.norm();
  const double norm2 = vec2.norm();
  if (norm1 <= std::numeric_limits<double>::epsilon() ||
      norm2 <= std::numeric_limits<double>::epsilon()) {
    return 0.0;
  }

  const double cross = vec1.x() * vec2.y() - vec1.y() * vec2.x();
  const double dot = vec1.dot(vec2);
  return std::atan2(std::abs(cross), dot);
}

double limit_min_max(double input, double min, double max)
{
  if (input > max)
    return max;
  else if (input < min)
    return min;
  return input;
}

// typeconvert

void rotation_matrix(geometry_msgs::msg::Quaternion Quaternion, cv::Mat & dst, bool inverse)
{
  geometry_msgs::msg::Quaternion & q = Quaternion; // 别名
  return rotation_matrix(Eigen::Quaterniond(q.w, q.x, q.y, q.z), dst, inverse);
}

void rotation_matrix(Eigen::Quaterniond q, cv::Mat & dst, bool inverse)
{
  q.normalize();
  Eigen::Matrix3d R_eigen = q.toRotationMatrix();

  cv::eigen2cv(R_eigen, dst);

  if (inverse) {
    dst = dst.t();
  }
}

geometry_msgs::msg::Quaternion ros_quaterniond(const cv::Mat & rvec)
{
  Eigen::Quaterniond q = quaterniond(rvec);  // 用Eigen处理
  geometry_msgs::msg::Quaternion ros_q;
  ros_q.w = q.w();
  ros_q.x = q.x();
  ros_q.y = q.y();
  ros_q.z = q.z();
  return ros_q;
}

Eigen::Quaterniond quaterniond(const cv::Mat & R)
{
  cv::Mat rmat;
  if(R.rows == 3 && R.cols == 1) {
    cv::Rodrigues(R, rmat);
  } else if(R.rows == 3 && R.cols == 3) {
    rmat = R;
  } else {
    RCLCPP_ERROR(rclcpp::get_logger("aim_util"),"用于转换成四元数的cv::Mat格式不对！既不是旋转向量也不是旋转矩阵");
    return Eigen::Quaterniond(1.0, 0.0, 0.0, 0.0); // 单位四元数，表示不发生旋转
  }

  Eigen::Matrix3d rmat_eigen;
  cv::cv2eigen(rmat, rmat_eigen);

  Eigen::Quaterniond q(rmat_eigen);
  return q;
}

Eigen::Vector3d eulers(cv::Mat R, int axis0, int axis1, int axis2, bool extrinsic){
  Eigen::Quaterniond q = quaterniond(R);
  Eigen::Vector3d eu = aim_util::eulers(q, axis0, axis1, axis2, extrinsic);
  return eu;
}

}  // namespace aim_util