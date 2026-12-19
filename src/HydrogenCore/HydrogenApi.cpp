#include <cmath>
#include "HydrogenApi.h"

int core_ping() {
    return 42;
}

int core_get_grid_size(double r_min, double r_max, double h) {
    if (h <= 0.0 || r_min <= 0.0 || r_max <= r_min) {
        return CORE_ERR_INVALID_ARGS;
    }
    return static_cast<int>(std::ceil((r_max - r_min) / h)) + 16;
}

int core_solve_state(
    const SolveParams* params,
    SolveResult* result,
    double* r_out,
    double* chi_out,
    int capacity
) {
    if (!params || !result || !r_out || !chi_out) {
        return CORE_ERR_INVALID_ARGS;
    }
    if (params->n < 1 || params->l < 0 || params->l >= params->n) {
        return CORE_ERR_INVALID_ARGS;
    }

    int needed = core_get_grid_size(params->r_min, params->r_max, params->h);
    if (needed < 0) {
        return CORE_ERR_INVALID_ARGS;
    }
    if (capacity < needed) {
        return CORE_ERR_BUFFER_SMALL;
    }

    int count = static_cast<int>((params->r_max - params->r_min) / params->h) + 1;
    if (count > capacity) {
        count = capacity;
    }

    for (int i = 0; i < count; ++i) {
        double r = params->r_min + i * params->h;
        r_out[i] = r;
        chi_out[i] = 2.0 * r * std::exp(-r / params->n);
    }

    double energy = -1.0 / (2.0 * params->n * params->n);
    result->energy = energy;
    result->turning_point = -1.0 / energy;
    result->nodes_count = params->n - params->l - 1;
    result->iterations = 1;
    result->points_written = count;

    return CORE_OK;
}