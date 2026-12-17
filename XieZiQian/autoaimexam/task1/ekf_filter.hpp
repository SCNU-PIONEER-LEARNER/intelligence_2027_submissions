#pragma once

#include <Eigen/Dense>

#include "basic_target.hpp"
#include "ifilter.hpp"

//扩展卡尔曼滤波
class EKFFilter : public IFilter {
public:
    void predict(BasicTarget& target, double dt) override {
        const Eigen::MatrixXd F = target.F(dt);
        target.setState(F * target.getState());//x' = Fx
        target.setCovariance(F * target.getCovariance() * F.transpose() + target.Q(dt));//P' = FPF^T + Q
    }

    void update(BasicTarget& target, const Eigen::VectorXd& z_meas) override {
        const Eigen::VectorXd x = target.getState();
        const Eigen::MatrixXd P = target.getCovariance();

        const Eigen::MatrixXd H = target.H_jacobian(x);
        const Eigen::VectorXd z_pred = target.h_predict(x);
        const Eigen::VectorXd y = target.z_substract(z_meas, z_pred);

        const Eigen::MatrixXd S = H * P * H.transpose() + target.R();
        const Eigen::MatrixXd K = P * H.transpose() * S.inverse();

        target.setState(x + K * y);
        target.setCovariance((Eigen::MatrixXd::Identity(P.rows(), P.cols()) - K * H) * P);
    }
};
