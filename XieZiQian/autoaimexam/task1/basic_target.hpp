#pragma once
#include <memory>
#include <Eigen/Dense>
#include "ifilter.hpp"

class BasicTarget {
protected:
    Eigen::VectorXd X_;//状态
    Eigen::MatrixXd P_;//协方差
    State_e state_{};//状态机状态
    StateMachineParams_s state_params_;//状态机参数

    //滤波策略
    std::shared_ptr<IFilter> filter_;

public:
    virtual ~BasicTarget() = default;

    explicit BasicTarget(int _dim, StateMachineParams_s _state_params, std::shared_ptr<IFilter> filter)
        : X_(Eigen::VectorXd::Zero(_dim)),
          P_(Eigen::MatrixXd::Identity(_dim, _dim)),
          state_params_(_state_params),
          filter_(filter) {}

    //允许运行时动态切换滤波器
    void setFilter(std::shared_ptr<IFilter> filter) { filter_ = filter; }

    //供Filter使用
    Eigen::VectorXd& getState() { return X_; }
    Eigen::MatrixXd& getCovariance() { return P_; }
    void setState(const Eigen::VectorXd& x) { X_ = x; }
    void setCovariance(const Eigen::MatrixXd& p) { P_ = p; }

    virtual Eigen::MatrixXd F(double _dt) const = 0;
    virtual Eigen::MatrixXd Q(double _dt) const = 0;
    virtual Eigen::MatrixXd R() const = 0;//量测噪声
    virtual Eigen::VectorXd h_predict(const Eigen::VectorXd& _x) const = 0;//量测预测h(x)
    virtual Eigen::MatrixXd H_jacobian(const Eigen::VectorXd& _x) const = 0;//量测雅可比H(x)

    virtual Eigen::VectorXd z_substract(Eigen::VectorXd _z_meas, Eigen::VectorXd _z_pred) const {
        return _z_meas - _z_pred;
    }

    //针对IESKF需要的流形操作
    virtual Eigen::VectorXd boxplus(const Eigen::VectorXd& state, const Eigen::VectorXd& delta) const {
        return state + delta; //如果状态是四元数等流形，派生类需重写此函数
    }
    virtual Eigen::VectorXd boxminus(const Eigen::VectorXd& s1, const Eigen::VectorXd& s2) const {
        return s1 - s2;
    }

    void predict(double dt) {
        if (filter_) filter_->predict(*this, dt);
    }

    void update(const Eigen::VectorXd& z_meas) {
        if (filter_) filter_->update(*this, z_meas);
    }
};
