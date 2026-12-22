#include "TestFramework.h"
#include "../HydrogenCore/OdeCore.h"

#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

using hydrogen::State;

TEST_CASE(OdeCore_UeffAndSchrodingerRhs) {
    CHECK_NEAR(hydrogen::u_eff(1.0, 0), -1.0, 1e-15);
    CHECK_NEAR(hydrogen::u_eff(1.0, 1), 0.0, 1e-15);
    CHECK_NEAR(hydrogen::u_eff(2.0, 2), 0.25, 1e-15);

    const State dy = hydrogen::schrodinger_rhs(1.0, { 2.0, 3.0 }, -0.125, 1);
    CHECK_NEAR(dy.y0, 3.0, 1e-15);
    CHECK_NEAR(dy.y1, 0.5, 1e-15);

    bool threw_zero = false;
    try {
        (void)hydrogen::u_eff(0.0, 0);
    }
    catch (const std::domain_error&) {
        threw_zero = true;
    }
    CHECK(threw_zero);

    bool threw_nan = false;
    try {
        (void)hydrogen::u_eff(std::numeric_limits<double>::quiet_NaN(), 1);
    }
    catch (const std::domain_error&) {
        threw_nan = true;
    }
    CHECK(threw_nan);

    bool threw_neg_l = false;
    try {
        (void)hydrogen::u_eff(1.0, -1);
    }
    catch (const std::invalid_argument&) {
        threw_neg_l = true;
    }
    CHECK(threw_neg_l);
}

TEST_CASE(OdeCore_Rk4HarmonicOscillatorOrder4) {
    auto oscillator_rhs = [](double, const State& y) -> State {
        return { y.y1, -y.y0 };
        };

    const double x_end = 10.0;
    const double exact_y0 = std::sin(x_end);
    const double exact_y1 = std::cos(x_end);
    const int steps_list[] = { 100, 200, 400, 800, 1600 };

    double prev_err = 0.0;
    std::cout << std::scientific << std::setprecision(4);

    for (int n : steps_list) {
        const double h = x_end / static_cast<double>(n);
        State y{ 0.0, 1.0 };

        for (int i = 0; i < n; ++i) {
            const double x = i * h;
            y = hydrogen::rk4_step(x, y, h, oscillator_rhs);
        }

        const double err_y0 = std::abs(y.y0 - exact_y0);
        const double err_y1 = std::abs(y.y1 - exact_y1);

        if (prev_err > 0.0) {
            const double ratio = prev_err / err_y0;
            const double order = std::log2(ratio);
            std::cout << "    h=" << h
                << "  err_y0=" << err_y0
                << "  err_y1=" << err_y1
                << "  ratio=" << std::fixed << std::setprecision(2) << ratio
                << "  p=" << order << std::scientific << std::setprecision(4) << "\n";
            CHECK(order > 3.95 && order < 4.08);
        }
        else {
            std::cout << "    h=" << h
                << "  err_y0=" << err_y0
                << "  err_y1=" << err_y1 << "\n";
            CHECK(err_y0 < 1e-5);
        }

        prev_err = err_y0;
    }

    CHECK(prev_err < 2e-10);
}

TEST_CASE(OdeCore_Rk4BackwardIntegration) {
    auto oscillator_rhs = [](double, const State& y) -> State {
        return { y.y1, -y.y0 };
        };

    const double x_start = 10.0;
    const int n = 1000;
    const double h = -x_start / static_cast<double>(n);
    State y{ std::sin(x_start), std::cos(x_start) };

    for (int i = 0; i < n; ++i) {
        const double x = x_start + i * h;
        y = hydrogen::rk4_step(x, y, h, oscillator_rhs);
    }

    CHECK_NEAR(y.y0, 0.0, 1e-8);
    CHECK_NEAR(y.y1, 1.0, 1e-8);
}

TEST_CASE(OdeCore_Rk4Hydrogen1sExactSegment) {
    const double energy = -0.5;
    const int l = 0;
    const double r_start = 3.0;
    const double r_end = 1.0;
    const int n = 200;
    const double h = (r_end - r_start) / static_cast<double>(n);

    auto rhs = [energy, l](double r, const State& y) {
        return hydrogen::schrodinger_rhs(r, y, energy, l);
        };

    State y{
        2.0 * r_start * std::exp(-r_start),
        2.0 * (1.0 - r_start) * std::exp(-r_start)
    };

    for (int i = 0; i < n; ++i) {
        const double r = r_start + i * h;
        y = hydrogen::rk4_step(r, y, h, rhs);
    }

    const double exact_chi = 2.0 * r_end * std::exp(-r_end);
    const double exact_dchi = 2.0 * (1.0 - r_end) * std::exp(-r_end);

    CHECK_NEAR(y.y0, exact_chi, 1e-7);
    CHECK_NEAR(y.y1, exact_dchi, 1e-7);
}