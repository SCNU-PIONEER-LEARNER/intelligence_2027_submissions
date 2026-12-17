#pragma once

#include <Eigen/Dense>

#include "basic_target.hpp"
#include "ifilter.hpp"

//迭代误差状态卡尔曼滤波
class IESKFFilter : public IFilter {
    // IESKF 需要用到流形/误差状态操作，需要 target 提供 boxplus (⊕) 和 boxminus (⊖)
public:
    void predict(BasicTarget& target, double dt) override { /* 待写 */ }
    void update(BasicTarget& target, const Eigen::VectorXd& z_meas) override { /* 待写 */ }
};
