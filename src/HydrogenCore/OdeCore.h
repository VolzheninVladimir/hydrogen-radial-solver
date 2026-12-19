#pragma once

#include <stdexcept>

namespace hydrogen {

    struct State {
        double y0 = 0.0;
        double y1 = 0.0;
    };

    inline State operator+(const State& a, const State& b) {
        return { a.y0 + b.y0, a.y1 + b.y1 };
    }

    inline State operator*(double s, const State& v) {
        return { s * v.y0, s * v.y1 };
    }

    inline State operator*(const State& v, double s) {
        return { v.y0 * s, v.y1 * s };
    }

    inline double u_eff(double r, int l) {
        if (!(r > 0.0)) {
            throw std::domain_error("r must be strictly positive");
        }
        if (l < 0) {
            throw std::invalid_argument("l must be non-negative");
        }
        const double coulomb = -1.0 / r;
        if (l == 0) {
            return coulomb;
        }
        const double centrifugal = static_cast<double>(l * (l + 1)) / (2.0 * r * r);
        return coulomb + centrifugal;
    }

    inline State schrodinger_rhs(double r, const State& y, double energy, int l) {
        const double u = u_eff(r, l);
        return { y.y1, 2.0 * (u - energy) * y.y0 };
    }

    template <typename RhsFn>
    inline State rk4_step(double r, const State& y, double h, RhsFn&& rhs) {
        const double half_h = 0.5 * h;
        const State k1 = rhs(r, y);
        const State k2 = rhs(r + half_h, y + half_h * k1);
        const State k3 = rhs(r + half_h, y + half_h * k2);
        const State k4 = rhs(r + h, y + h * k3);
        return y + (h / 6.0) * (k1 + 2.0 * k2 + 2.0 * k3 + k4);
    }

}