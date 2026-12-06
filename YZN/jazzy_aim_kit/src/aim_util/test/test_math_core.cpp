#include "aim_util/math_core.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

namespace
{
constexpr double kPi = 3.14159265358979323846;
}

TEST(MathTools, LimitRadHandlesLargeAndNonFiniteInputs)
{
  EXPECT_NEAR(aim_util::limit_rad(5.0 * kPi), kPi, 1e-12);
  EXPECT_NEAR(aim_util::limit_rad(-kPi), kPi, 1e-12);
  EXPECT_NEAR(aim_util::limit_rad(1e12 * kPi + 0.25), 0.25, 1e-3);
  EXPECT_TRUE(std::isinf(aim_util::limit_rad(std::numeric_limits<double>::infinity())));
  EXPECT_TRUE(std::isnan(aim_util::limit_rad(std::numeric_limits<double>::quiet_NaN())));
}

TEST(MathTools, AbsoluteAngleIsStableAtParallelAndOppositeVectors)
{
  EXPECT_NEAR(aim_util::get_abs_angle(Eigen::Vector2d(1.0, 0.0),
                                      Eigen::Vector2d(2.0, 1e-15)), 0.0, 1e-12);
  EXPECT_NEAR(aim_util::get_abs_angle(Eigen::Vector2d(1.0, 0.0),
                                      Eigen::Vector2d(-1.0, 0.0)), kPi, 1e-12);
  EXPECT_DOUBLE_EQ(aim_util::get_abs_angle(Eigen::Vector2d::Zero(),
                                           Eigen::Vector2d::UnitX()), 0.0);
}

TEST(MathTools, CartesianAndSphericalConversionsRoundTrip)
{
  const Eigen::Vector3d xyz(1.2, -2.3, 0.7);
  const Eigen::Vector3d recovered = aim_util::ypd2xyz(aim_util::xyz2ypd(xyz));
  EXPECT_NEAR((recovered - xyz).norm(), 0.0, 1e-12);
}

TEST(MathTools, EulerConversionRejectsInvalidAxisAndZeroQuaternion)
{
  EXPECT_THROW(
    aim_util::eulers(Eigen::Quaterniond::Identity(), -1, 1, 2), std::invalid_argument);
  const auto result = aim_util::eulers(Eigen::Quaterniond(0.0, 0.0, 0.0, 0.0), 2, 1, 0);
  EXPECT_TRUE(result.isZero(0.0));
}

TEST(MathTools, MatToMatrixSupportsFloatAndDouble)
{
  cv::Mat float_matrix = cv::Mat::eye(3, 3, CV_32F);
  cv::Mat double_matrix = cv::Mat::eye(3, 3, CV_64F);
  EXPECT_TRUE(aim_util::MatToMatrix(float_matrix).isApprox(Eigen::Matrix3d::Identity()));
  EXPECT_TRUE(aim_util::MatToMatrix(double_matrix).isApprox(Eigen::Matrix3d::Identity()));
  EXPECT_THROW(aim_util::MatToMatrix(cv::Mat::eye(2, 2, CV_64F)), std::invalid_argument);
}
