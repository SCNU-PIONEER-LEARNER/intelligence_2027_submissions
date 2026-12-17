#pragma once

#include <Eigen/Dense>

class BasicTarget;//前向声明

class IFilter {
public:
    virtual ~IFilter() = default;

    //预测与更新
    virtual void predict(BasicTarget& target, double dt) = 0;
    virtual void update(BasicTarget& target, const Eigen::VectorXd& z_meas) = 0;
};
