#include "dpll/solver.hpp"

#include <cstdlib>
#include <utility>

namespace dpll {
namespace {

class Solver {
public:
    explicit Solver(const Formula& formula)
        : formula_(formula), assignment_(static_cast<std::size_t>(formula.variable_count) + 1, 0) {}

    SolveResult run() {
        const bool sat = search();
        stats_.propagations = (literal_checks_ + 63) / 64;
        return SolveResult{sat, sat ? assignment_ : std::vector<std::int8_t>{}, stats_};
    }

private:
    bool assign_literal(int literal) {
        const int variable = std::abs(literal);
        const std::int8_t value = literal > 0 ? 1 : -1;
        std::int8_t& slot = assignment_[static_cast<std::size_t>(variable)];
        if (slot == value) {
            return true;
        }
        if (slot == -value) {
            ++stats_.conflicts;
            return false;
        }
        slot = value;
        trail_.push_back(variable);
        return true;
    }

    void undo(std::size_t mark) {
        while (trail_.size() > mark) {
            assignment_[static_cast<std::size_t>(trail_.back())] = 0;
            trail_.pop_back();
        }
    }

    bool unit_propagate() {
        bool changed = true;
        while (changed) {
            changed = false;
            for (const Clause& clause : formula_.clauses) {
                bool satisfied = false;
                int open_count = 0;
                int unit_literal = 0;

                for (const int literal : clause.literals) {
                    ++literal_checks_;
                    const std::int8_t value = assignment_[static_cast<std::size_t>(std::abs(literal))];
                    if ((literal > 0 && value == 1) || (literal < 0 && value == -1)) {
                        satisfied = true;
                        break;
                    }
                    if (value == 0) {
                        ++open_count;
                        unit_literal = literal;
                    }
                }

                if (satisfied) {
                    continue;
                }
                if (open_count == 0) {
                    ++stats_.conflicts;
                    return false;
                }
                if (open_count == 1) {
                    if (!assign_literal(unit_literal)) {
                        return false;
                    }
                    changed = true;
                }
            }
        }
        return true;
    }

    bool clause_is_satisfied(const Clause& clause) const {
        for (const int literal : clause.literals) {
            const std::int8_t value = assignment_[static_cast<std::size_t>(std::abs(literal))];
            if ((literal > 0 && value == 1) || (literal < 0 && value == -1)) {
                return true;
            }
        }
        return false;
    }

    bool assign_pure_literals() {
        std::vector<int> polarity(static_cast<std::size_t>(formula_.variable_count) + 1, 0);

        for (const Clause& clause : formula_.clauses) {
            if (clause_is_satisfied(clause)) {
                continue;
            }
            for (const int literal : clause.literals) {
                const int variable = std::abs(literal);
                if (assignment_[static_cast<std::size_t>(variable)] != 0) {
                    continue;
                }
                const int sign = literal > 0 ? 1 : -1;
                int& seen = polarity[static_cast<std::size_t>(variable)];
                if (seen == 0) {
                    seen = sign;
                } else if (seen != sign) {
                    seen = 2;
                }
            }
        }

        bool changed = false;
        for (int variable = 1; variable <= formula_.variable_count; ++variable) {
            const int sign = polarity[static_cast<std::size_t>(variable)];
            if (sign == 1 || sign == -1) {
                if (!assign_literal(sign * variable)) {
                    return false;
                }
                ++stats_.pure_literals;
                changed = true;
            }
        }
        return changed;
    }

    bool simplify() {
        while (true) {
            if (!unit_propagate()) {
                return false;
            }
            if (!assign_pure_literals()) {
                return true;
            }
        }
    }

    bool all_clauses_satisfied() const {
        for (const Clause& clause : formula_.clauses) {
            if (!clause_is_satisfied(clause)) {
                return false;
            }
        }
        return true;
    }

    int first_unassigned_variable() const {
        for (int variable = 1; variable <= formula_.variable_count; ++variable) {
            if (assignment_[static_cast<std::size_t>(variable)] == 0) {
                return variable;
            }
        }
        return 0;
    }

    bool search() {
        const std::size_t mark = trail_.size();
        if (!simplify()) {
            undo(mark);
            return false;
        }
        if (all_clauses_satisfied()) {
            return true;
        }

        const int variable = first_unassigned_variable();
        if (variable == 0) {
            undo(mark);
            return false;
        }

        for (const int literal : {variable, -variable}) {
            const std::size_t branch_mark = trail_.size();
            ++stats_.decisions;
            if (assign_literal(literal) && search()) {
                return true;
            }
            undo(branch_mark);
        }

        undo(mark);
        return false;
    }

    const Formula& formula_;
    std::vector<std::int8_t> assignment_;
    std::vector<int> trail_;
    SolverStats stats_;
    std::uint64_t literal_checks_ = 0;
};

}

SolveResult solve(const Formula& formula) {
    return Solver(formula).run();
}

bool model_satisfies(const Formula& formula, const std::vector<std::int8_t>& assignment) {
    if (assignment.size() != static_cast<std::size_t>(formula.variable_count) + 1) {
        return false;
    }
    for (const Clause& clause : formula.clauses) {
        bool satisfied = false;
        for (const int literal : clause.literals) {
            const std::int8_t value = assignment[static_cast<std::size_t>(std::abs(literal))];
            if ((literal > 0 && value == 1) || (literal < 0 && value == -1)) {
                satisfied = true;
                break;
            }
        }
        if (!satisfied) {
            return false;
        }
    }
    return true;
}

}
