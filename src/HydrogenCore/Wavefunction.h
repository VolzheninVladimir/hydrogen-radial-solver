#pragma once

#include "ShootingSolver.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace hydrogen {

    struct WavefunctionData {
        std::vector<double> r;
        std::vector<double> chi;
        double norm_integral_raw = 0.0;
        int nodes_count = 0;
    };

    inline double simpson_uniform(const std::vector<double>& f, double h) {
        if (!(h > 0.0)) {
            throw std::invalid_argument("h must be strictly positive");
        }
        const size_t m = f.size();
        if (m < 2) {
            return 0.0;
        }

        const size_t n = m - 1;
        if (n == 1) {
            return 0.5 * h * (f[0] + f[1]);
        }

        size_t simpson13_end = n;
        double tail = 0.0;
        if (n % 2 == 1) {
            simpson13_end = n - 3;
            tail = (3.0 * h / 8.0) * (
                f[n - 3] + 3.0 * f[n - 2] + 3.0 * f[n - 1] + f[n]
                );
        }

        double main_part = 0.0;
        if (simpson13_end >= 2) {
            double sum = f[0] + f[simpson13_end];
            for (size_t i = 1; i < simpson13_end; ++i) {
                sum += ((i % 2 == 1) ? 4.0 : 2.0) * f[i];
            }
            main_part = (h / 3.0) * sum;
        }

        return main_part + tail;
    }

    inline double hermite_sq_segment(double delta, const State& left, const State& right) {
        const double fa = left.y0 * left.y0;
        const double fb = right.y0 * right.y0;
        const double dfa = 2.0 * left.y0 * left.y1;
        const double dfb = 2.0 * right.y0 * right.y1;
        return 0.5 * delta * (fa + fb) + (delta * delta / 12.0) * (dfa - dfb);
    }

    inline int count_nodes(const std::vector<double>& chi) {
        int nodes = 0;
        double last_nonzero = 0.0;
        for (double v : chi) {
            if (v == 0.0) {
                continue;
            }
            if ((last_nonzero > 0.0 && v < 0.0) || (last_nonzero < 0.0 && v > 0.0)) {
                ++nodes;
            }
            last_nonzero = v;
        }
        return nodes;
    }

    inline WavefunctionData build_wavefunction(
        double energy,
        int l,
        double h,
        double r_min,
        double r_max,
        double r_match
    ) {
        if (!(energy < 0.0) || l < 0 || !(h > 0.0) ||
            !(r_min > 0.0) || !(r_match > r_min) || !(r_max > r_match)) {
            throw std::invalid_argument("invalid build_wavefunction parameters");
        }

        auto rhs = [energy, l](double r, const State& y) {
            return schrodinger_rhs(r, y, energy, l);
            };

        constexpr double rescale_limit = 1e100;
        constexpr double rescale_factor = 1e-100;

        int n_steps_l = static_cast<int>((r_match - r_min) / h);
        while (n_steps_l > 0 && r_min + static_cast<double>(n_steps_l) * h > r_match) {
            --n_steps_l;
        }

        std::vector<double> left_r;
        std::vector<State> left_y;
        left_r.reserve(static_cast<size_t>(n_steps_l) + 2);
        left_y.reserve(static_cast<size_t>(n_steps_l) + 2);

        State y = left_boundary_state(r_min, l);
        left_r.push_back(r_min);
        left_y.push_back(y);

        auto push_left_step = [&](double r_from, double step, double r_to) {
            y = rk4_step(r_from, y, step, rhs);
            if (std::abs(y.y0) > rescale_limit || std::abs(y.y1) > rescale_limit) {
                y = rescale_factor * y;
                for (State& s : left_y) {
                    s = rescale_factor * s;
                }
            }
            left_r.push_back(r_to);
            left_y.push_back(y);
            };

        for (int i = 0; i < n_steps_l; ++i) {
            const double r_curr = r_min + static_cast<double>(i) * h;
            const double r_next = r_min + static_cast<double>(i + 1) * h;
            push_left_step(r_curr, h, r_next);
        }

        const double r_last_l = r_min + static_cast<double>(n_steps_l) * h;
        const double rem_l = r_match - r_last_l;
        const bool has_rem_l = rem_l > 1e-14;
        if (has_rem_l) {
            push_left_step(r_last_l, rem_l, r_match);
        }

        int n_steps_r = static_cast<int>((r_max - r_match) / h);
        while (n_steps_r > 0 && r_max - static_cast<double>(n_steps_r) * h < r_match) {
            --n_steps_r;
        }

        std::vector<double> right_r;
        std::vector<State> right_y;
        right_r.reserve(static_cast<size_t>(n_steps_r) + 2);
        right_y.reserve(static_cast<size_t>(n_steps_r) + 2);

        y = right_boundary_state(energy);
        right_r.push_back(r_max);
        right_y.push_back(y);

        auto push_right_step = [&](double r_from, double step, double r_to) {
            y = rk4_step(r_from, y, step, rhs);
            if (std::abs(y.y0) > rescale_limit || std::abs(y.y1) > rescale_limit) {
                y = rescale_factor * y;
                for (State& s : right_y) {
                    s = rescale_factor * s;
                }
            }
            right_r.push_back(r_to);
            right_y.push_back(y);
            };

        for (int i = 0; i < n_steps_r; ++i) {
            const double r_curr = r_max - static_cast<double>(i) * h;
            const double r_next = r_max - static_cast<double>(i + 1) * h;
            push_right_step(r_curr, -h, r_next);
        }

        const double r_last_r = r_max - static_cast<double>(n_steps_r) * h;
        const double rem_r = r_last_r - r_match;
        const bool has_rem_r = rem_r > 1e-14;
        if (has_rem_r) {
            push_right_step(r_last_r, -rem_r, r_match);
        }

        std::reverse(right_r.begin(), right_r.end());
        std::reverse(right_y.begin(), right_y.end());

        const double chi_l_match = left_y.back().y0;
        const double chi_r_match = right_y.front().y0;
        if (!(std::abs(chi_r_match) > 1e-300)) {
            throw std::runtime_error("right branch vanished at matching point");
        }

        const double alpha = chi_l_match / chi_r_match;
        for (State& s : right_y) {
            s = alpha * s;
        }

        std::vector<double> f_left_uniform(static_cast<size_t>(n_steps_l) + 1);
        for (int i = 0; i <= n_steps_l; ++i) {
            const double v = left_y[static_cast<size_t>(i)].y0;
            f_left_uniform[static_cast<size_t>(i)] = v * v;
        }
        double integral = simpson_uniform(f_left_uniform, h);
        if (has_rem_l) {
            integral += hermite_sq_segment(rem_l, left_y[static_cast<size_t>(n_steps_l)], left_y.back());
        }

        const size_t right_uniform_start = has_rem_r ? 1 : 0;
        if (has_rem_r) {
            integral += hermite_sq_segment(rem_r, right_y[0], right_y[1]);
        }
        std::vector<double> f_right_uniform(static_cast<size_t>(n_steps_r) + 1);
        for (int i = 0; i <= n_steps_r; ++i) {
            const double v = right_y[right_uniform_start + static_cast<size_t>(i)].y0;
            f_right_uniform[static_cast<size_t>(i)] = v * v;
        }
        integral += simpson_uniform(f_right_uniform, h);

        if (!(integral > 0.0) || !std::isfinite(integral)) {
            throw std::runtime_error("invalid normalization integral");
        }

        const double inv_norm = 1.0 / std::sqrt(integral);
        const double sign = (left_y.front().y0 < 0.0) ? -1.0 : 1.0;
        const double scale = sign * inv_norm;

        WavefunctionData wf;
        wf.norm_integral_raw = integral;
        const size_t total_points = left_r.size() + right_r.size() - 1;
        wf.r.reserve(total_points);
        wf.chi.reserve(total_points);

        for (size_t i = 0; i < left_r.size(); ++i) {
            wf.r.push_back(left_r[i]);
            wf.chi.push_back(scale * left_y[i].y0);
        }
        for (size_t i = 1; i < right_r.size(); ++i) {
            wf.r.push_back(right_r[i]);
            wf.chi.push_back(scale * right_y[i].y0);
        }

        wf.nodes_count = count_nodes(wf.chi);
        return wf;
    }

}