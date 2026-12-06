#include "aim_util/ekf_core.hpp"

#include "aim_util/build_flags.hpp"

namespace aim_util
{

ExtendedKalmanFilter::ExtendedKalmanFilter(
  const Eigen::VectorXd & x0, const Eigen::MatrixXd & P0,
  std::function<Eigen::VectorXd(const Eigen::VectorXd &, const Eigen::VectorXd &)> x_add)
: X(x0), P(P0), I(Eigen::MatrixXd::Identity(x0.rows(), x0.rows())), x_add(std::move(x_add))
{
  data["residual_yaw"] = 0.0;
  data["residual_pitch"] = 0.0;
  data["residual_distance"] = 0.0;
  data["residual_angle"] = 0.0;
  data["nis"] = 0.0;
  data["nees"] = 0.0;
  data["nis_fail"] = 0.0;
  data["nees_fail"] = 0.0;
  data["recent_nis_failures"] = 0.0;
}

Eigen::VectorXd ExtendedKalmanFilter::predict(const Eigen::MatrixXd & F, const Eigen::MatrixXd & Q)
{
  return predict(F, Q, [&](const Eigen::VectorXd & x) { return F * x; });
}

Eigen::VectorXd ExtendedKalmanFilter::predict(
  const Eigen::MatrixXd & F, const Eigen::MatrixXd & Q,
  std::function<Eigen::VectorXd(const Eigen::VectorXd &)> f)
{
  // P = F P F^T + Q
  P = F * P * F.transpose() + Q;
  // 对称化，抑制数值漂移
  P = 0.5 * (P + P.transpose());
  X = f(X);
  return X;
}

Eigen::VectorXd ExtendedKalmanFilter::update(
  const Eigen::VectorXd & z, const Eigen::MatrixXd & H, const Eigen::MatrixXd & R,
  std::function<Eigen::VectorXd(const Eigen::VectorXd &, const Eigen::VectorXd &)> z_subtract)
{
  return update(
    z, H, R, [&](const Eigen::VectorXd & x) { return H * x; }, std::move(z_subtract));
}

Eigen::VectorXd ExtendedKalmanFilter::update(
  const Eigen::VectorXd & z, const Eigen::MatrixXd & H, const Eigen::MatrixXd & R,
  std::function<Eigen::VectorXd(const Eigen::VectorXd &)> h,
  std::function<Eigen::VectorXd(const Eigen::VectorXd &, const Eigen::VectorXd &)> z_subtract)
{
  const Eigen::VectorXd x_prior = X;

  // S = H P H^T + R，用 LDLT 代替显式 inverse，更稳更快
  Eigen::MatrixXd S = H * P * H.transpose() + R;
  S = 0.5 * (S + S.transpose());
  S.diagonal().array() += 1e-12;

  Eigen::LDLT<Eigen::MatrixXd> ldlt(S);
  Eigen::MatrixXd K;
  if (ldlt.info() == Eigen::Success) {
    // K = P H^T S^{-1}
    K = (ldlt.solve(H * P)).transpose();
  } else {
    // 退化回伪逆路径，避免更新完全跳过
    K = P * H.transpose() * S.completeOrthogonalDecomposition().pseudoInverse();
  }

  // Joseph 形式后验协方差，保证对称半正定
  const Eigen::MatrixXd I_KH = I - K * H;
  P = I_KH * P * I_KH.transpose() + K * R * K.transpose();
  P = 0.5 * (P + P.transpose());

  const Eigen::VectorXd innovation = z_subtract(z, h(X));
  X = x_add(X, K * innovation);

#if (ENABLE_CHI_SQUARE_TEST__)
  // 卡方检验：修复原先未定义变量 x 的问题，统一使用更新后的 X / x_prior
  const Eigen::VectorXd residual = innovation;
  // 使用更新后的 P 与 residual 评估 NIS；NEES 用状态增量相对先验
  const double nis = residual.transpose() * ldlt.solve(residual);
  Eigen::LDLT<Eigen::MatrixXd> p_ldlt(P);
  double nees = 0.0;
  if (p_ldlt.info() == Eigen::Success) {
    const Eigen::VectorXd dx = X - x_prior;
    nees = dx.transpose() * p_ldlt.solve(dx);
  }

  // 卡方检验阈值（自由度=4，取置信水平 95% 的近似阈值，保持与历史配置一致）
  constexpr double nis_threshold = 0.711;
  constexpr double nees_threshold = 0.711;

  data["nis_fail"] = 0.0;
  data["nees_fail"] = 0.0;
  if (nis > nis_threshold) {
    ++nis_count_;
    data["nis_fail"] = 1.0;
  }
  if (nees > nees_threshold) {
    ++nees_count_;
    data["nees_fail"] = 1.0;
  }
  ++total_count_;
  last_nis = nis;

  recent_nis_failures.push_back(nis > nis_threshold ? 1 : 0);
  if (recent_nis_failures.size() > window_size) {
    recent_nis_failures.pop_front();
  }

  const int recent_failures =
    std::accumulate(recent_nis_failures.begin(), recent_nis_failures.end(), 0);
  const double recent_rate =
    recent_nis_failures.empty()
      ? 0.0
      : static_cast<double>(recent_failures) / static_cast<double>(recent_nis_failures.size());

  if (residual.size() > 0) {
    data["residual_yaw"] = residual[0];
  }
  if (residual.size() > 1) {
    data["residual_pitch"] = residual[1];
  }
  if (residual.size() > 2) {
    data["residual_distance"] = residual[2];
  }
  if (residual.size() > 3) {
    data["residual_angle"] = residual[3];
  }
  data["nis"] = nis;
  data["nees"] = nees;
  data["recent_nis_failures"] = recent_rate;
#else
  (void)x_prior;
#endif

  return X;
}

}  // namespace aim_util
