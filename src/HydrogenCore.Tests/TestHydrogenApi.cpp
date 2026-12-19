#include "TestFramework.h"
#include "../HydrogenCore/HydrogenApi.h"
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

TEST_CASE(Api_SolveStateStubContract) {
    int cap = core_get_grid_size(1e-4, 20.0, 0.01);
    SolveParams p{ 1, 0, 0.01, 1e-4, 20.0, 1e-10, METHOD_BIDIRECTIONAL_BISECTION };
    SolveResult res{};
    std::vector<double> r(cap), chi(cap);

    CHECK_EQ(core_solve_state(&p, &res, r.data(), chi.data(), 10), CORE_ERR_BUFFER_SMALL);
    CHECK_EQ(core_solve_state(&p, &res, r.data(), chi.data(), cap), CORE_OK);
    CHECK_NEAR(res.energy, -0.5, 1e-12);
    CHECK_EQ(res.nodes_count, 0);
    CHECK(res.points_written > 0 && res.points_written <= cap);
}