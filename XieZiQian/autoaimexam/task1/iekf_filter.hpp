#pragma once

#include <Eigen/Dense>

#include "basic_target.hpp"
#include "ifilter.hpp"

//迭代扩展卡尔曼滤波
class IEKFFilter : public IFilter {
public:
    void predict(BasicTarget& target, double dt) override { /* 待写 */ }
    void update(BasicTarget& target, const Eigen::VectorXd& z_meas) override { /* 待写 */ }
};
