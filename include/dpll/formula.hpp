#pragma once

#include <vector>

namespace dpll {

struct Clause {
    std::vector<int> literals;
};

struct Formula {
    int variable_count = 0;
    std::vector<Clause> clauses;
};

}
