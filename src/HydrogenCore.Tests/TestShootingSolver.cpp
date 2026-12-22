#include "TestFramework.h"
#include "../HydrogenCore/ShootingSolver.h"

#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

TEST_CASE(ShootingSolver_TurningPointAndDomain) {
    CHECK_NEAR(hydrogen::u_min(1), -0.25, 1e-15);
    CHECK_NEAR(hydrogen::u_min(2), -1.0 / 12.0, 1e-15);

    CHECK_NEAR(hydrogen::turning_point(-0.5, 0), 2.0, 1e-14);
    CHECK_NEAR(hydrogen::turning_point(-0.125, 0), 8.0, 1e-14);
    CHECK_NEAR(hydrogen::turning_point(-0.125, 1), 4.0 * (1.0 + std::sqrt(0.5)), 1e-13);
    CHECK_NEAR(hydrogen::turning_point(-1.0 / 18.0, 2), 9.0 * (1.0 + 1.0 / std::sqrt(3.0)), 1e-13);

    bool threw_pos_e = false;
    try {
        (void)hydrogen::turning_point(0.0, 0);
    }
    catch (const std::domain_error&) {
        threw_pos_e = true;
    }
    CHECK(threw_pos_e);

    bool threw_below_well = false;
    try {
        (void)hydrogen::turning_point(-0.26, 1);
    }
    catch (const std::domain_error&) {
        threw_below_well = true;
    }
    CHECK(threw_below_well);
}

TEST_CASE(ShootingSolver_BisectionSqrt2) {
    auto f = [](double x) { return x * x - 2.0; };
    const auto res = hydrogen::bisection(f, 1.0, 2.0, 1e-12);

    CHECK(res.converged);
    CHECK_NEAR(res.root, std::sqrt(2.0), 1e-12);
    CHECK(res.iterations >= 39 && res.iterations <= 42);

    const auto bad = hydrogen::bisection(f, 2.0, 3.0, 1e-12);
    CHECK(!bad.converged);
}

TEST_CASE(ShootingSolver_SkipsPolesForL0) {
    const auto brackets = hydrogen::scan_brackets(0, 0.01, 1e-4, 60.0, 2, -0.01, 250);
    CHECK_EQ(brackets.size(), static_cast<size_t>(3));
    CHECK_EQ(brackets[0].nodes, 0);
    CHECK_EQ(brackets[1].nodes, 1);
    CHECK_EQ(brackets[2].nodes, 2);
}

TEST_CASE(ShootingSolver_AllSixHydrogenStates) {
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

    std::vector<double> energies;
    energies.reserve(6);

    std::cout << "    state  nr      E_num           E_exact         |err|         r_m       iters\n";
    for (const auto& s : specs) {
        const auto res = hydrogen::find_eigenvalue(s.n, s.l, h, r_min, r_max, tol);
        const double exact_e = -1.0 / (2.0 * static_cast<double>(s.n * s.n));
        const double abs_err = std::abs(res.energy - exact_e);

        std::cout << "    " << std::setw(4) << s.label
            << std::setw(4) << res.nodes_count
            << std::fixed << std::setprecision(10) << std::setw(16) << res.energy
            << std::setw(16) << exact_e
            << std::scientific << std::setprecision(3) << std::setw(13) << abs_err
            << std::fixed << std::setprecision(4) << std::setw(10) << res.turning_point
            << std::setw(7) << res.iterations << "\n";

        CHECK(res.found);
        CHECK_EQ(res.nodes_count, s.n - s.l - 1);
        CHECK_NEAR(res.energy, exact_e, 1e-6);
        energies.push_back(res.energy);
    }

    const double split_n2 = std::abs(energies[1] - energies[2]);
    const double split_n3_sp = std::abs(energies[3] - energies[4]);
    const double split_n3_sd = std::abs(energies[3] - energies[5]);
    const double split_n3_pd = std::abs(energies[4] - energies[5]);
    const double split_n3 = std::max({ split_n3_sp, split_n3_sd, split_n3_pd });

    std::cout << std::scientific << std::setprecision(3)
        << "    degeneracy split n=2: " << split_n2
        << ", n=3: " << split_n3 << "\n";

    CHECK(split_n2 < 1e-6);
    CHECK(split_n3 < 1e-6);
}