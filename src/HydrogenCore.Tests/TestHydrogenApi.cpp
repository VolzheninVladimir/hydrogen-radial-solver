#include "TestFramework.h"
#include "../HydrogenCore/HydrogenApi.h"

#include <algorithm>
#include <cmath>
#include <vector>

TEST_CASE(Api_PingReturns42) {
    CHECK_EQ(core_ping(), 42);
}

TEST_CASE(Api_GridSizeValidation) {
    int cap = core_get_grid_size(1e-4, 20.0, 0.01);
    CHECK(cap > 2000);
    CHECK_EQ(core_get_grid_size(20.0, 1e-4, 0.01), CORE_ERR_INVALID_ARGS);
    CHECK_EQ(core_get_grid_size(1e-4, 20.0, 0.0), CORE_ERR_INVALID_ARGS);
}

TEST_CASE(Api_SolveStateReal1sContract) {
    int cap = core_get_grid_size(1e-4, 20.0, 0.005);
    SolveParams p{ 1, 0, 0.005, 1e-4, 20.0, 1e-10, METHOD_BIDIRECTIONAL_BISECTION };
    SolveResult res{};
    std::vector<double> r(static_cast<size_t>(cap)), chi(static_cast<size_t>(cap));

    CHECK_EQ(core_solve_state(&p, &res, r.data(), chi.data(), 10), CORE_ERR_BUFFER_SMALL);
    CHECK_EQ(core_solve_state(&p, &res, r.data(), chi.data(), cap), CORE_OK);
    CHECK_NEAR(res.energy, -0.5, 1e-6);
    CHECK_NEAR(res.turning_point, 2.0, 1e-5);
    CHECK_EQ(res.nodes_count, 0);
    CHECK(res.iterations > 0);
    CHECK(res.points_written > 3000 && res.points_written <= cap);
    CHECK(chi[0] > 0.0);

    double max_err = 0.0;
    for (int i = 0; i < res.points_written; ++i) {
        const double ex = 2.0 * r[static_cast<size_t>(i)] * std::exp(-r[static_cast<size_t>(i)]);
        max_err = std::max(max_err, std::abs(chi[static_cast<size_t>(i)] - ex));
    }
    CHECK(max_err < 1e-5);
}