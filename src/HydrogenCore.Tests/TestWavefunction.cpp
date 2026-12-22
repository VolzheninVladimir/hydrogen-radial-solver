#include "TestFramework.h"
#include "../HydrogenCore/Wavefunction.h"

#include <cmath>
#include <iomanip>
#include <iostream>
#include <vector>

namespace {

    double exact_chi(double r, int n, int l) {
        if (n == 1 && l == 0) {
            return 2.0 * r * std::exp(-r);
        }
        if (n == 2 && l == 0) {
            return (r / std::sqrt(2.0)) * (1.0 - 0.5 * r) * std::exp(-0.5 * r);
        }
        if (n == 2 && l == 1) {
            return (r * r / (2.0 * std::sqrt(6.0))) * std::exp(-0.5 * r);
        }
        if (n == 3 && l == 0) {
            return (2.0 * r / (3.0 * std::sqrt(3.0))) *
                (1.0 - (2.0 * r) / 3.0 + (2.0 * r * r) / 27.0) * std::exp(-r / 3.0);
        }
        if (n == 3 && l == 1) {
            return (8.0 * r * r / (27.0 * std::sqrt(6.0))) *
                (1.0 - r / 6.0) * std::exp(-r / 3.0);
        }
        if (n == 3 && l == 2) {
            return (4.0 * r * r * r / (81.0 * std::sqrt(30.0))) * std::exp(-r / 3.0);
        }
        throw std::invalid_argument("unsupported (n, l)");
    }

    double trapz_nonuniform(const std::vector<double>& r, const std::vector<double>& chi) {
        double sum = 0.0;
        for (size_t i = 0; i + 1 < r.size(); ++i) {
            const double dr = r[i + 1] - r[i];
            const double fa = chi[i] * chi[i];
            const double fb = chi[i + 1] * chi[i + 1];
            sum += 0.5 * dr * (fa + fb);
        }
        return sum;
    }

}

TEST_CASE(Wavefunction_SimpsonOrder4EvenAndOdd) {
    constexpr double pi = 3.14159265358979323846;
    const double exact = 2.0;

    const int even_list[] = { 10, 20, 40, 80 };
    double prev_err = 0.0;
    for (int n : even_list) {
        const double h = pi / static_cast<double>(n);
        std::vector<double> f(static_cast<size_t>(n) + 1);
        for (int i = 0; i <= n; ++i) {
            f[static_cast<size_t>(i)] = std::sin(static_cast<double>(i) * h);
        }
        const double err = std::abs(hydrogen::simpson_uniform(f, h) - exact);
        if (prev_err > 0.0) {
            const double order = std::log2(prev_err / err);
            CHECK(order > 3.95 && order < 4.05);
        }
        prev_err = err;
    }

    const int n_odd = 41;
    const double h_odd = pi / static_cast<double>(n_odd);
    std::vector<double> f_odd(static_cast<size_t>(n_odd) + 1);
    for (int i = 0; i <= n_odd; ++i) {
        f_odd[static_cast<size_t>(i)] = std::sin(static_cast<double>(i) * h_odd);
    }
    CHECK_NEAR(hydrogen::simpson_uniform(f_odd, h_odd), exact, 1e-6);
}

TEST_CASE(Wavefunction_AllSixStatesMatchAnalytics) {
    struct StateSpec {
        const char* label;
        int n;
        int l;
    };

    const StateSpec specs[] = {
        { "1s", 1, 0 },
        { "2s", 2, 0 },
        { "2p", 2, 1 },
        { "3s", 3, 0 },
        { "3p", 3, 1 },
        { "3d", 3, 2 }
    };

    const double h = 0.005;
    const double r_min = 1e-4;
    const double r_max = 60.0;
    const double tol = 1e-10;

    std::cout << "    state  pts    nr     norm_check    max|dChi|      max|dP|\n";
    for (const auto& s : specs) {
        const auto ev = hydrogen::find_eigenvalue(s.n, s.l, h, r_min, r_max, tol);
        CHECK(ev.found);

        const auto wf = hydrogen::build_wavefunction(
            ev.energy, s.l, h, r_min, r_max, ev.matching_point
        );

        CHECK(wf.r.size() == wf.chi.size());
        CHECK(wf.r.size() > 1000);
        CHECK(wf.chi.front() > 0.0);
        CHECK_EQ(wf.nodes_count, s.n - s.l - 1);

        for (size_t i = 0; i + 1 < wf.r.size(); ++i) {
            CHECK(wf.r[i] < wf.r[i + 1]);
        }

        double max_dchi = 0.0;
        double max_dp = 0.0;
        for (size_t i = 0; i < wf.r.size(); ++i) {
            const double ex = exact_chi(wf.r[i], s.n, s.l);
            max_dchi = std::max(max_dchi, std::abs(wf.chi[i] - ex));
            max_dp = std::max(max_dp, std::abs(wf.chi[i] * wf.chi[i] - ex * ex));
        }

        const double norm_check = trapz_nonuniform(wf.r, wf.chi);

        std::cout << "    " << std::setw(4) << s.label
            << std::setw(7) << wf.r.size()
            << std::setw(5) << wf.nodes_count
            << std::fixed << std::setprecision(8) << std::setw(14) << norm_check
            << std::scientific << std::setprecision(3) << std::setw(13) << max_dchi
            << std::setw(13) << max_dp << "\n";

        CHECK_NEAR(norm_check, 1.0, 1e-5);
        CHECK(max_dchi < 1e-5);
        CHECK(max_dp < 1e-5);
    }
}