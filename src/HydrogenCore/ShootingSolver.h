#pragma once

#include "OdeCore.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace hydrogen {

    struct BranchEval {
        State state{};
        int nodes = 0;
    };

    struct MismatchEval {
        double value = 0.0;
        double r_match = 0.0;
        int nodes = 0;
        bool valid = false;
    };

    struct EnergyBracket {
        double e_low = 0.0;
        double e_high = 0.0;
        int nodes = 0;
    };

    struct RootResult {
        double root = 0.0;
        int iterations = 0;
        bool converged = false;
    };

    struct EigenvalueResult {
        double energy = 0.0;
        double turning_point = 0.0;
        double matching_point = 0.0;
        int nodes_count = 0;
        int iterations = 0;
        bool found = false;
    };

    inline bool same_sign(double a, double b) {
        return (a > 0.0 && b > 0.0) || (a < 0.0 && b < 0.0);
    }

    inline double u_min(int l) {
        if (l < 1) {
            throw std::invalid_argument("u_min is finite only for l >= 1");
        }
        return -1.0 / (2.0 * static_cast<double>(l * (l + 1)));
    }

    inline double turning_point(double energy, int l) {
        if (!(energy < 0.0)) {
            throw std::domain_error("energy must be strictly negative");
        }
        if (l < 0) {
            throw std::invalid_argument("l must be non-negative");
        }
        if (l == 0) {
            return -1.0 / energy;
        }
        const double disc = 1.0 + 2.0 * energy * static_cast<double>(l * (l + 1));
        if (!(disc > 0.0)) {
            throw std::domain_error("energy must be strictly above effective potential minimum");
        }
        return (1.0 + std::sqrt(disc)) / (-2.0 * energy);
    }

    inline double matching_point(double energy, int l, double r_min, double r_max, double h) {
        if (!(r_min > 0.0) || !(r_max > r_min) || !(h > 0.0)) {
            throw std::invalid_argument("invalid radial grid parameters");
        }
        const double rm = turning_point(energy, l);
        const double low_bound = std::min(r_min + h, 0.5 * (r_min + r_max));
        const double high_bound = std::max(low_bound, std::min(0.9 * r_max, r_max - h));
        return std::clamp(rm, low_bound, high_bound);
    }

    inline State left_boundary_state(double r_min, int l) {
        const double r_pow_l = (l == 0) ? 1.0 : std::pow(r_min, l);
        const double r_pow_lp1 = r_pow_l * r_min;
        const double lp1 = static_cast<double>(l + 1);
        const double lp2 = static_cast<double>(l + 2);
        const double chi = r_pow_lp1 * (1.0 - r_min / lp1);
        const double dchi = lp1 * r_pow_l - (lp2 / lp1) * r_pow_lp1;
        return { chi, dchi };
    }

    inline State right_boundary_state(double energy) {
        const double kappa = std::sqrt(-2.0 * energy);
        constexpr double tail_amp = 1e-10;
        return { tail_amp, -kappa * tail_amp };
    }

    inline BranchEval integrate_left(double energy, int l, double r_min, double r_match, double h) {
        auto rhs = [energy, l](double r, const State& y) {
            return schrodinger_rhs(r, y, energy, l);
            };

        State y = left_boundary_state(r_min, l);
        double last_nonzero_y0 = y.y0;
        int nodes = 0;

        auto advance = [&](double r, double step) {
            y = rk4_step(r, y, step, rhs);
            if (y.y0 != 0.0) {
                if ((last_nonzero_y0 > 0.0 && y.y0 < 0.0) || (last_nonzero_y0 < 0.0 && y.y0 > 0.0)) {
                    ++nodes;
                }
                last_nonzero_y0 = y.y0;
            }
            constexpr double rescale_limit = 1e100;
            constexpr double rescale_factor = 1e-100;
            if (std::abs(y.y0) > rescale_limit || std::abs(y.y1) > rescale_limit) {
                y = rescale_factor * y;
                last_nonzero_y0 *= rescale_factor;
            }
            };

        int n_steps = static_cast<int>((r_match - r_min) / h);
        while (n_steps > 0 && r_min + static_cast<double>(n_steps) * h > r_match) {
            --n_steps;
        }

        for (int i = 0; i < n_steps; ++i) {
            const double r = r_min + static_cast<double>(i) * h;
            advance(r, h);
        }

        const double r_curr = r_min + static_cast<double>(n_steps) * h;
        const double rem = r_match - r_curr;
        if (rem > 1e-14) {
            advance(r_curr, rem);
        }

        return { y, nodes };
    }

    inline State integrate_right(double energy, int l, double r_max, double r_match, double h) {
        auto rhs = [energy, l](double r, const State& y) {
            return schrodinger_rhs(r, y, energy, l);
            };

        State y = right_boundary_state(energy);

        auto advance = [&](double r, double step) {
            y = rk4_step(r, y, step, rhs);
            constexpr double rescale_limit = 1e100;
            constexpr double rescale_factor = 1e-100;
            if (std::abs(y.y0) > rescale_limit || std::abs(y.y1) > rescale_limit) {
                y = rescale_factor * y;
            }
            };

        int n_steps = static_cast<int>((r_max - r_match) / h);
        while (n_steps > 0 && r_max - static_cast<double>(n_steps) * h < r_match) {
            --n_steps;
        }

        for (int i = 0; i < n_steps; ++i) {
            const double r = r_max - static_cast<double>(i) * h;
            advance(r, -h);
        }

        const double r_curr = r_max - static_cast<double>(n_steps) * h;
        const double rem = r_match - r_curr;
        if (rem < -1e-14) {
            advance(r_curr, rem);
        }

        return y;
    }

    inline MismatchEval evaluate_mismatch(double energy, int l, double h, double r_min, double r_max) {
        if (!(energy < 0.0) || l < 0) {
            return {};
        }
        if (l >= 1 && !(1.0 + 2.0 * energy * static_cast<double>(l * (l + 1)) > 0.0)) {
            return {};
        }

        const double r_match = matching_point(energy, l, r_min, r_max, h);
        const BranchEval left = integrate_left(energy, l, r_min, r_match, h);
        const State right = integrate_right(energy, l, r_max, r_match, h);

        if (!std::isfinite(left.state.y0) || !std::isfinite(left.state.y1) ||
            !std::isfinite(right.y0) || !std::isfinite(right.y1)) {
            return {};
        }
        if (std::abs(left.state.y0) <= 1e-300 || std::abs(right.y0) <= 1e-300) {
            return { 0.0, r_match, left.nodes, false };
        }

        const double log_deriv_left = left.state.y1 / left.state.y0;
        const double log_deriv_right = right.y1 / right.y0;
        const double diff = log_deriv_left - log_deriv_right;

        return { diff, r_match, left.nodes, std::isfinite(diff) };
    }

    template <typename Fn>
    inline RootResult bisection(Fn&& f, double a, double b, double tol = 1e-10, int max_iter = 200) {
        if (!(a <= b) || !(tol > 0.0) || max_iter < 1) {
            throw std::invalid_argument("invalid bisection parameters");
        }

        double fa = f(a);
        double fb = f(b);
        if (!std::isfinite(fa) || !std::isfinite(fb)) {
            return { 0.0, 0, false };
        }
        if (fa == 0.0) {
            return { a, 0, true };
        }
        if (fb == 0.0) {
            return { b, 0, true };
        }
        if (same_sign(fa, fb)) {
            return { 0.0, 0, false };
        }

        int iter = 0;
        while (iter < max_iter) {
            const double mid = a + 0.5 * (b - a);
            if ((b - a) <= tol || !(a < mid && mid < b)) {
                return { mid, iter, true };
            }

            ++iter;
            const double fm = f(mid);
            if (!std::isfinite(fm)) {
                return { mid, iter, false };
            }
            if (fm == 0.0) {
                return { mid, iter, true };
            }

            if (same_sign(fa, fm)) {
                a = mid;
                fa = fm;
            }
            else {
                b = mid;
                fb = fm;
            }
        }

        return { a + 0.5 * (b - a), iter, false };
    }

    inline std::vector<EnergyBracket> scan_brackets(
        int l,
        double h,
        double r_min,
        double r_max,
        int max_nodes = 5,
        double e_high_limit = -0.005,
        int scan_points = 300
    ) {
        if (l < 0 || !(h > 0.0) || !(r_min > 0.0) || !(r_max > r_min) ||
            max_nodes < 0 || !(e_high_limit < 0.0) || scan_points < 2) {
            throw std::invalid_argument("invalid scan_brackets parameters");
        }

        const double e_low_limit = (l == 0) ? -0.6 : u_min(l) * (1.0 - 1e-4);
        if (!(e_low_limit < e_high_limit)) {
            return {};
        }

        const double ratio = e_high_limit / e_low_limit;
        std::vector<EnergyBracket> brackets;

        double prev_e = e_low_limit;
        MismatchEval prev = evaluate_mismatch(prev_e, l, h, r_min, r_max);

        for (int i = 1; i <= scan_points; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(scan_points);
            const double cur_e = e_low_limit * std::pow(ratio, t);
            const MismatchEval cur = evaluate_mismatch(cur_e, l, h, r_min, r_max);

            if (prev.valid && cur.valid) {
                if (cur.value == 0.0 && cur.nodes <= max_nodes) {
                    brackets.push_back({ cur_e, cur_e, cur.nodes });
                }
                else if (prev.nodes == cur.nodes && prev.nodes <= max_nodes &&
                    prev.value > 0.0 && cur.value < 0.0) {
                    brackets.push_back({ prev_e, cur_e, cur.nodes });
                }
            }

            prev_e = cur_e;
            prev = cur;

            if (cur.valid && cur.nodes > max_nodes) {
                break;
            }
        }

        return brackets;
    }

    inline EigenvalueResult find_eigenvalue(
        int n,
        int l,
        double h,
        double r_min,
        double r_max,
        double tol = 1e-10
    ) {
        if (n < 1 || l < 0 || l >= n || !(h > 0.0) || !(r_min > 0.0) ||
            !(r_max > r_min) || !(tol > 0.0)) {
            throw std::invalid_argument("invalid find_eigenvalue parameters");
        }

        const int target_nodes = n - l - 1;
        const double e_high_limit = std::min(-0.005, -0.2 / (2.0 * static_cast<double>(n * n)));
        const auto brackets = scan_brackets(l, h, r_min, r_max, target_nodes, e_high_limit, 300);

        for (const auto& br : brackets) {
            if (br.nodes != target_nodes) {
                continue;
            }

            auto f = [l, h, r_min, r_max](double e) {
                return evaluate_mismatch(e, l, h, r_min, r_max).value;
                };

            const RootResult root = bisection(f, br.e_low, br.e_high, tol);
            if (!root.converged) {
                return {};
            }

            const MismatchEval check = evaluate_mismatch(root.root, l, h, r_min, r_max);
            if (!check.valid) {
                return {};
            }

            return {
                root.root,
                turning_point(root.root, l),
                check.r_match,
                check.nodes,
                root.iterations,
                true
            };
        }

        return {};
    }

}