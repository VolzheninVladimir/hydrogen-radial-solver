#include "HydrogenApi.h"
#include "ShootingSolver.h"
#include "Wavefunction.h"

#include <cmath>
#include <cstring>

int core_ping() {
    return 42;
}

int core_get_grid_size(double r_min, double r_max, double h) {
    if (!(h > 0.0) || !(r_min > 0.0) || !(r_max > r_min)) {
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
    if (!(params->h > 0.0) || !(params->r_min > 0.0) ||
        !(params->r_max > params->r_min) || !(params->tol > 0.0)) {
        return CORE_ERR_INVALID_ARGS;
    }
    if (params->method != METHOD_BIDIRECTIONAL_BISECTION) {
        return CORE_ERR_INVALID_ARGS;
    }

    const int needed = core_get_grid_size(params->r_min, params->r_max, params->h);
    if (needed < 0) {
        return CORE_ERR_INVALID_ARGS;
    }
    if (capacity < needed) {
        return CORE_ERR_BUFFER_SMALL;
    }

    try {
        const hydrogen::EigenvalueResult ev = hydrogen::find_eigenvalue(
            params->n,
            params->l,
            params->h,
            params->r_min,
            params->r_max,
            params->tol
        );
        if (!ev.found) {
            return CORE_ERR_NO_ROOT;
        }

        const hydrogen::WavefunctionData wf = hydrogen::build_wavefunction(
            ev.energy,
            params->l,
            params->h,
            params->r_min,
            params->r_max,
            ev.matching_point
        );

        const int count = static_cast<int>(wf.r.size());
        if (count > capacity) {
            return CORE_ERR_BUFFER_SMALL;
        }

        std::memcpy(r_out, wf.r.data(), static_cast<size_t>(count) * sizeof(double));
        std::memcpy(chi_out, wf.chi.data(), static_cast<size_t>(count) * sizeof(double));

        result->energy = ev.energy;
        result->turning_point = ev.turning_point;
        result->nodes_count = wf.nodes_count;
        result->iterations = ev.iterations;
        result->points_written = count;
        return CORE_OK;
    }
    catch (...) {
        return CORE_ERR_INTERNAL;
    }
}