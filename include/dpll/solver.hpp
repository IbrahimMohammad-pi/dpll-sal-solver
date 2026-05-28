#pragma once

#include "dpll/formula.hpp"

#include <cstdint>
#include <vector>

namespace dpll {

struct SolverStats {
    std::uint64_t decisions = 0;
    std::uint64_t propagations = 0;
    std::uint64_t pure_literals = 0;
    std::uint64_t conflicts = 0;
};

struct SolveResult {
    bool satisfiable = false;
    std::vector<std::int8_t> assignment;
    SolverStats stats;
};

SolveResult solve(const Formula& formula);
bool model_satisfies(const Formula& formula, const std::vector<std::int8_t>& assignment);

}
