// Created by Chengfu Zou
// Copyright (C) FYT Vision Group. All rights reserved.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "aim_util/ballistics.hpp"

#include <cmath>

namespace aim_util
{
namespace
{
constexpr double kMaxPitchAbs = M_PI / 2.5;
constexpr double kMinCos = 1e-6;

inline bool isFiniteTarget(const Eigen::Vector3d & p) noexcept
{
  return std::isfinite(p.x()) && std::isfinite(p.y()) && std::isfinite(p.z());
}
}  // namespace

bool TrajectoryCompensator::compensate(
  const Eigen::Vector3d & target_position, double & pitch) const noexcept
{
  if (!isFiniteTarget(target_position) || velocity <= kMinCos || iteration_times <= 0) {
    return false;
  }

  const double target_height = target_position.z();
  const double distance = horizontalDistance(target_position);
  if (!std::isfinite(distance) || distance < 0.0) {
    return false;
  }

  double iterative_height = target_height;
  double impact_height = 0.0;
  double angle = std::atan2(target_height, distance);
  double dh = 0.0;

  for (int i = 0; i < iteration_times; ++i) {
    angle = std::atan2(iterative_height, distance);
    if (std::abs(angle) > kMaxPitchAbs) {
      break;
    }
    impact_height = calculateTrajectory(distance, angle);
    if (!std::isfinite(impact_height)) {
      return false;
    }
    dh = target_height - impact_height;
    if (std::abs(dh) < height_tolerance) {
      break;
    }
    iterative_height += dh;
  }

  if (std::abs(dh) > height_tolerance || std::abs(angle) > kMaxPitchAbs || !std::isfinite(angle)) {
    return false;
  }
  pitch = angle;
  return true;
}

std::vector<std::pair<double, double>> TrajectoryCompensator::getTrajectory(
  double distance, double angle) const noexcept
{
  std::vector<std::pair<double, double>> trajectory;
  if (!(distance > 0.0) || !std::isfinite(distance) || !std::isfinite(angle)) {
    return trajectory;
  }

  const double step = trajectory_step > 1e-6 ? trajectory_step : 0.03;
  const std::size_t expected = static_cast<std::size_t>(distance / step) + 2U;
  trajectory.reserve(expected);

  for (double x = 0.0; x < distance; x += step) {
    trajectory.emplace_back(x, calculateTrajectory(x, angle));
  }
  return trajectory;
}

double IdealCompensator::calculateTrajectory(const double x, const double angle) const noexcept
{
  const double cos_a = std::cos(angle);
  if (std::abs(cos_a) < kMinCos || velocity <= kMinCos) {
    return 0.0;
  }
  const double t = x / (velocity * cos_a);
  return velocity * std::sin(angle) * t - 0.5 * gravity * t * t;
}

double IdealCompensator::getFlyingTime(const Eigen::Vector3d & target_position) const noexcept
{
  if (!isFiniteTarget(target_position) || velocity <= kMinCos) {
    return 0.0;
  }
  const double distance = horizontalDistance(target_position);
  const double angle = std::atan2(target_position.z(), distance);
  const double cos_a = std::cos(angle);
  if (std::abs(cos_a) < kMinCos) {
    return 0.0;
  }
  return distance / (velocity * cos_a);
}

double ResistanceCompensator::calculateTrajectory(const double x, const double angle) const noexcept
{
  const double cos_a = std::cos(angle);
  if (std::abs(cos_a) < kMinCos || velocity <= kMinCos) {
    return 0.0;
  }
  // 阻力接近 0 时退化为理想弹道，避免 exp/r 数值问题
  if (resistance < 1e-4) {
    const double t = x / (velocity * cos_a);
    return velocity * std::sin(angle) * t - 0.5 * gravity * t * t;
  }
  const double r = resistance;
  const double t = (std::exp(r * x) - 1.0) / (r * velocity * cos_a);
  return velocity * std::sin(angle) * t - 0.5 * gravity * t * t;
}

double ResistanceCompensator::getFlyingTime(const Eigen::Vector3d & target_position) const noexcept
{
  if (!isFiniteTarget(target_position) || velocity <= kMinCos) {
    return 0.0;
  }
  const double distance = horizontalDistance(target_position);
  const double angle = std::atan2(target_position.z(), distance);
  const double cos_a = std::cos(angle);
  if (std::abs(cos_a) < kMinCos) {
    return 0.0;
  }
  if (resistance < 1e-4) {
    return distance / (velocity * cos_a);
  }
  const double r = resistance;
  return (std::exp(r * distance) - 1.0) / (r * velocity * cos_a);
}
}  // namespace aim_util
