#pragma once

#include <Eigen/Dense>

#include "basic_target.hpp"
#include "ifilter.hpp"

class LKFFilter : public IFilter {
public:
    void predict(BasicTarget& target, double dt) override {
        const Eigen::MatrixXd F = target.F(dt);
        target.setState(F * target.getState());//x' = Fx
        target.setCovariance(F * target.getCovariance() * F.transpose() + target.Q(dt));//P' = FPF^T + Q
    }

    void update(BasicTarget& target, const Eigen::VectorXd& z_meas) override {
        const Eigen::VectorXd x = target.getState();
        const Eigen::MatrixXd P = target.getCovariance();

        const Eigen::MatrixXd H = target.H_jacobian(x);//线性系统下H为常量矩阵
        const Eigen::VectorXd y = target.z_substract(z_meas, H * x);//y = z - Hx'
        const Eigen::MatrixXd S = H * P * H.transpose() + target.R();//S = HP'H^T + R
        const Eigen::MatrixXd K = P * H.transpose() * S.inverse();//K = P'H^TS^(-1)

        target.setState(x + K * y);//x = x' + Ky
        target.setCovariance((Eigen::MatrixXd::Identity(P.rows(), P.cols()) - K * H) * P);//P = (I - KH)P'
    }
};
