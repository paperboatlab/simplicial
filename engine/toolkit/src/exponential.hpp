#pragma once

// e^M, for the linear models a PID is tuned with (pid_tuning.cpp, plant_test.cpp).

#include <cmath>

#include <Eigen/Core>
#include <Eigen/LU>

namespace paperboat::toolkit {

// M's rows and columns scaled against each other by powers of 2, so one of a fast and a slow part keeps its digits:
// M becomes T⁻¹ M T, and T's diagonal is returned.
inline Eigen::VectorXd balance(Eigen::MatrixXd& m) {
  Eigen::VectorXd t = Eigen::VectorXd::Ones(m.rows());
  bool again = true;
  for (int pass = 0; again && pass < 100; ++pass) {
    again = false;
    for (Eigen::Index i = 0; i < m.rows(); ++i) {
      const double diagonal = std::abs(m(i, i));
      const double column = m.col(i).cwiseAbs().sum() - diagonal, row = m.row(i).cwiseAbs().sum() - diagonal;
      if (column == 0.0 && row == 0.0) continue;
      // one that nothing drives, or that drives nothing, can have any unit: the other side becomes 1
      const double by = std::exp2(std::round(column == 0.0 ? std::log2(row)
                                             : row == 0.0  ? -std::log2(column)
                                                           : 0.5 * std::log2(row / column)));
      if (by == 1.0) continue;
      m.col(i) *= by, m.row(i) /= by, t(i) *= by, again = true;
    }
  }
  return t;
}

// e^M by scaling and a Padé approximant.
inline Eigen::MatrixXd exponential(Eigen::MatrixXd m) {
  const Eigen::VectorXd t = balance(m);
  const double norm = m.cwiseAbs().colwise().sum().maxCoeff();
  const int squarings = norm > 0.5 ? static_cast<int>(std::ceil(std::log2(norm / 0.5))) : 0;
  const Eigen::MatrixXd x = m * std::exp2(-squarings), one = Eigen::MatrixXd::Identity(m.rows(), m.cols());
  const double c[] = {1.0, 0.5, 5.0 / 44, 1.0 / 66, 1.0 / 792, 1.0 / 15840, 1.0 / 665280};
  Eigen::MatrixXd power = one, num = one, den = one;
  for (int k = 1; k <= 6; ++k) {
    power = power * x;
    num += c[k] * power, den += (k % 2 ? -c[k] : c[k]) * power;
  }
  Eigen::MatrixXd out = den.partialPivLu().solve(num);
  for (int i = 0; i < squarings; ++i) out = out * out;
  return t.asDiagonal() * out * t.cwiseInverse().asDiagonal();
}

}  // namespace paperboat::toolkit
