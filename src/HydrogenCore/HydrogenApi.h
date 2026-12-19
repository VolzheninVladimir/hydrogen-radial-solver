#pragma once

#ifdef _WIN32
#define CORE_API extern "C" __declspec(dllexport)
#else
#define CORE_API extern "C"
#endif

enum CoreStatus : int {
    CORE_OK = 0,
    CORE_ERR_INVALID_ARGS = -1,
    CORE_ERR_BUFFER_SMALL = -2,
    CORE_ERR_NO_ROOT = -3,
    CORE_ERR_INTERNAL = -4
};

enum SolverMethod : int {
    METHOD_BIDIRECTIONAL_BISECTION = 0,
    METHOD_BIDIRECTIONAL_SECANT = 1,
    METHOD_ONESIDED_RIGHT_TO_LEFT = 2
};

struct SolveParams {
    int n;
    int l;
    double h;
    double r_min;
    double r_max;
    double tol;
    int method;
};

struct SolveResult {
    double energy;
    double turning_point;
    int nodes_count;
    int iterations;
    int points_written;
};

CORE_API int core_ping();

CORE_API int core_get_grid_size(double r_min, double r_max, double h);

CORE_API int core_solve_state(
    const SolveParams* params,
    SolveResult* result,
    double* r_out,
    double* chi_out,
    int capacity
);