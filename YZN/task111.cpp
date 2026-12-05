

```cpp
#pragma once

#include <variant>
#include <utility>
#include <Eigen/Dense>

// ===========================================================
// ============================================================
struct StateMachineParams_s {
    int    sensor_id   = 0;
    double gate_chi2   = 9.21;   // 卡方门限示例
};

// ============================================================
// 1. 滤波器标签：无状态空结构体
// ============================================================
struct LinearFilter    {};   // 普通线性 KF
struct ExtendedFilter  {};   // 标准 EKF
struct IteratedFilter  {};   // 迭代 EKF
struct IESErrorFilter  {};   // 迭代误差状态 KF（流形）

using FilterId = std::variant<LinearFilter, ExtendedFilter,
                              IteratedFilter, IESErrorFilter>;

// ============================================================
// 2. 前向声明
// ============================================================
class BasicTarget;

namespace kf {
    void step   (LinearFilter,   BasicTarget&, double dt);
    void step   (ExtendedFilter, BasicTarget&, double dt);
    void step   (IteratedFilter, BasicTarget&, double dt);
    void step   (IESErrorFilter, BasicTarget&, double dt);

    void measure(LinearFilter,   BasicTarget&, const Eigen::VectorXd& z);
    void measure(ExtendedFilter, BasicTarget&, const Eigen::VectorXd& z);
    void measure(IteratedFilter, BasicTarget&, const Eigen::VectorXd& z);
    void measure(IESErrorFilter, BasicTarget&, const Eigen::VectorXd& z);
}

// ============================================================
// 3. 目标基类：只保留模型接口 + 数据
// ============================================================
class BasicTarget {
public:
    explicit BasicTarget(int dim, StateMachineParams_s p)
        : x_(Eigen::VectorXd::Zero(dim)),
          P_(Eigen::MatrixXd::Identity(dim, dim)),
          params_(std::move(p)),
          filter_(ExtendedFilter{})   // 默认 EKF
    {}

    virtual ~BasicTarget() = default;

    // ---------------- 运行时切换滤波器 ----------------
    template<class FilterT>
    void useFilter() {
        // 若 FilterT 不在 FilterId 里，编译期直接报错
        filter_.template emplace<FilterT>();
    }

    // ---------------- 状态 / 协方差访问器 ----------------
    Eigen::VectorXd&       state()       { return x_; }
    const Eigen::VectorXd& state() const { return x_; }
    Eigen::MatrixXd&       cov()         { return P_; }
    const Eigen::MatrixXd& cov() const   { return P_; }

    void setState(const Eigen::VectorXd& v) { x_ = v; }
    void setCov  (const Eigen::MatrixXd& v) { P_ = v; }

    // ---------------- 模型接口（派生类实现） ----------------
    virtual Eigen::MatrixXd F(double dt) const                     = 0;
    virtual Eigen::MatrixXd Q(double dt) const                     = 0;
    virtual Eigen::MatrixXd H(int sensor_id) const                 = 0;
    virtual Eigen::MatrixXd R() const                              = 0;
    virtual Eigen::VectorXd h(const Eigen::VectorXd& x) const      = 0;

    // 观测残差（默认欧氏差；角度/四元数请重写）
    virtual Eigen::VectorXd residual(const Eigen::VectorXd& z,
                                     const Eigen::VectorXd& z_hat) const {
        return z - z_hat;
    }

    // 流形操作（默认向量直接加减；四元数等请重写）
    virtual Eigen::VectorXd boxplus (const Eigen::VectorXd& s,
                                     const Eigen::VectorXd& d) const {
        return s + d;
    }
    virtual Eigen::VectorXd boxminus(const Eigen::VectorXd& a,
                                     const Eigen::VectorXd& b) const {
        return a - b;
    }

    // ---------------- 委托入口（定义在文件末尾） ----------------
    void predict(double dt);
    void update(const Eigen::VectorXd& z);

protected:
    Eigen::VectorXd      x_;
    Eigen::MatrixXd      P_;
    StateMachineParams_s params_;
    FilterId             filter_;
};

// ============================================================
// 4. 滤波器算法：自由函数重载
// ============================================================
namespace kf {

// -------------------- 线性 KF --------------------
inline void step(LinearFilter, BasicTarget& t, double dt) {
    const Eigen::MatrixXd F = t.F(dt);
    t.setState(F * t.state());
    t.setCov(F * t.cov() * F.transpose() + t.Q(dt));
}

inline void measure(LinearFilter, BasicTarget& t, const Eigen::VectorXd& z) {
    const Eigen::MatrixXd H = t.H(0);
    const Eigen::MatrixXd P = t.cov();
    const Eigen::MatrixXd S = H * P * H.transpose() + t.R();
    const Eigen::MatrixXd K = P * H.transpose() * S.inverse();

    const Eigen::VectorXd nu = t.residual(z, t.h(t.state()));

    t.setState(t.state() + K * nu);
    t.setCov((Eigen::MatrixXd::Identity(P.rows(), P.cols()) - K * H) * P);
}

// -------------------- 标准 EKF --------------------
inline void step(ExtendedFilter, BasicTarget& t, double dt) {
    const Eigen::MatrixXd F = t.F(dt);
    t.setState(F * t.state());
    t.setCov(F * t.cov() * F.transpose() + t.Q(dt));
}

inline void measure(ExtendedFilter, BasicTarget& t, const Eigen::VectorXd& z) {
    const Eigen::MatrixXd H = t.H(0);
    const Eigen::MatrixXd P = t.cov();
    const Eigen::VectorXd x = t.state();

    const Eigen::VectorXd nu = t.residual(z, t.h(x));
    const Eigen::MatrixXd S  = H * P * H.transpose() + t.R();
    const Eigen::MatrixXd K  = P * H.transpose() * S.inverse();

    t.setState(x + K * nu);
    t.setCov((Eigen::MatrixXd::Identity(P.rows(), P.cols()) - K * H) * P);
}

// -------------------- 迭代 EKF --------------------
inline void step(IteratedFilter, BasicTarget& t, double dt) {
    const Eigen::MatrixXd F = t.F(dt);
    t.setState(F * t.state());
    t.setCov(F * t.cov() * F.transpose() + t.Q(dt));
}

inline void measure(IteratedFilter, BasicTarget& t, const Eigen::VectorXd& z) {
    const Eigen::VectorXd x0 = t.state();   // 先验线性化点（固定）
    const Eigen::MatrixXd P0 = t.cov();
    const Eigen::MatrixXd R  = t.R();
    const Eigen::MatrixXd I  = Eigen::MatrixXd::Identity(P0.rows(), P0.cols());

    Eigen::VectorXd x = x0;
    Eigen::MatrixXd P = P0;

    for (int it = 0; it < 10; ++it) {
        const Eigen::MatrixXd H  = t.H(0);
        // 在 x 处线性化，并补偿 (x - x0) 造成的一阶偏差
        const Eigen::VectorXd nu = t.residual(z, t.h(x)) + H * (x - x0);
        const Eigen::MatrixXd S  = H * P0 * H.transpose() + R;
        const Eigen::MatrixXd K  = P0 * H.transpose() * S.inverse();

        const Eigen::VectorXd dx = K * nu;
        x = x0 + dx;
        P = (I - K * H) * P0;

        if (dx.norm() < 1e-7) break;
    }

    t.setState(x);
    t.setCov(P);
}

// -------------------- 迭代误差状态 KF --------------------
inline void step(IESErrorFilter, BasicTarget& t, double dt) {
    const Eigen::MatrixXd F = t.F(dt);
    t.setState(F * t.state());
    t.setCov(F * t.cov() * F.transpose() + t.Q(dt));
}

inline void measure(IESErrorFilter, BasicTarget& t, const Eigen::VectorXd& z) {
    const Eigen::VectorXd x_bar = t.state();  // 预测的名义状态
    const Eigen::MatrixXd P