#include "dpll/dimacs.hpp"
#include "dpll/solver.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

dpll::Formula parse_text(const std::string& text) {
    std::istringstream input(text);
    return dpll::parse_dimacs(input);
}

void expect_parse_error(const std::string& text) {
    try {
        static_cast<void>(parse_text(text));
    } catch (const std::runtime_error&) {
        return;
    }
    assert(false && "expected DIMACS parse error");
}

void parser_accepts_comments_and_literals() {
    const dpll::Formula formula = parse_text(
        "c comment\n"
        "p cnf 3 2\n"
        "1 -2 0\n"
        "3 0\n");

    assert(formula.variable_count == 3);
    assert(formula.clauses.size() == 2);
    assert((formula.clauses[0].literals == std::vector<int>{1, -2}));
    assert((formula.clauses[1].literals == std::vector<int>{3}));
}

void parser_rejects_malformed_input() {
    expect_parse_error("1 0\n");
    expect_parse_error("p cnf 1 1\n1\n");
    expect_parse_error("p cnf 1 1\n2 0\n");
    expect_parse_error("p cnf 1 2\n1 0\n");
}

void solver_finds_simple_sat_model() {
    const dpll::Formula formula = parse_text(
        "p cnf 2 2\n"
        "1 0\n"
        "-1 2 0\n");

    const dpll::SolveResult result = dpll::solve(formula);
    assert(result.satisfiable);
    assert(dpll::model_satisfies(formula, result.assignment));
    assert(result.assignment[1] == 1);
    assert(result.assignment[2] == 1);
}

void solver_detects_simple_unsat() {
    const dpll::Formula formula = parse_text(
        "p cnf 1 2\n"
        "1 0\n"
        "-1 0\n");

    const dpll::SolveResult result = dpll::solve(formula);
    assert(!result.satisfiable);
    assert(result.assignment.empty());
    assert(result.stats.conflicts > 0);
}

void unit_propagation_solves_without_branching() {
    const dpll::Formula formula = parse_text(
        "p cnf 3 3\n"
        "1 0\n"
        "-1 2 0\n"
        "-2 3 0\n");

    const dpll::SolveResult result = dpll::solve(formula);
    assert(result.satisfiable);
    assert(result.stats.decisions == 0);
    assert(result.stats.propagations > 0);
    assert(dpll::model_satisfies(formula, result.assignment));
}

void pure_literals_are_assigned() {
    const dpll::Formula formula = parse_text(
        "p cnf 3 2\n"
        "1 2 0\n"
        "-2 3 0\n");

    const dpll::SolveResult result = dpll::solve(formula);
    assert(result.satisfiable);
    assert(result.stats.pure_literals >= 2);
    assert(dpll::model_satisfies(formula, result.assignment));
}

void model_checker_rejects_bad_models() {
    const dpll::Formula formula = parse_text(
        "p cnf 1 1\n"
        "1 0\n");
    const std::vector<std::int8_t> bad_assignment{0, -1};
    assert(!dpll::model_satisfies(formula, bad_assignment));
}

void empty_clause_is_unsat() {
    const dpll::Formula formula = parse_text(
        "p cnf 0 1\n"
        "0\n");
    const dpll::SolveResult result = dpll::solve(formula);
    assert(!result.satisfiable);
}

}

int main() {
    parser_accepts_comments_and_literals();
    parser_rejects_malformed_input();
    solver_finds_simple_sat_model();
    solver_detects_simple_unsat();
    unit_propagation_solves_without_branching();
    pure_literals_are_assigned();
    model_checker_rejects_bad_models();
    empty_clause_is_unsat();
    std::cout << "all tests passed\n";
    return 0;
}
