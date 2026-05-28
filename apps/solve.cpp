#include "dpll/dimacs.hpp"
#include "dpll/solver.hpp"

#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Options {
    std::string input_path;
    bool print_model = false;
    bool print_stats = false;
    bool check_model = false;
};

void usage() {
    std::cerr << "usage: dpll_solve <input.cnf> [--model] [--stats] [--check]\n";
}

Options parse_options(int argc, char** argv) {
    Options options;
    for (int index = 1; index < argc; ++index) {
        const std::string arg = argv[index];
        if (arg == "--model") {
            options.print_model = true;
        } else if (arg == "--stats") {
            options.print_stats = true;
        } else if (arg == "--check") {
            options.check_model = true;
        } else if (options.input_path.empty()) {
            options.input_path = arg;
        } else {
            throw std::runtime_error("unexpected argument: " + arg);
        }
    }
    if (options.input_path.empty()) {
        throw std::runtime_error("missing DIMACS input path");
    }
    return options;
}

void print_model(const std::vector<std::int8_t>& assignment) {
    std::cout << "v";
    for (std::size_t variable = 1; variable < assignment.size(); ++variable) {
        const int literal = assignment[variable] >= 0 ? static_cast<int>(variable)
                                                      : -static_cast<int>(variable);
        std::cout << ' ' << literal;
    }
    std::cout << " 0\n";
}

}

int main(int argc, char** argv) {
    try {
        const Options options = parse_options(argc, argv);
        const dpll::Formula formula = dpll::parse_dimacs_file(options.input_path);

        const auto start = std::chrono::steady_clock::now();
        const dpll::SolveResult result = dpll::solve(formula);
        const auto stop = std::chrono::steady_clock::now();
        const auto elapsed = std::chrono::duration<double>(stop - start).count();

        if (result.satisfiable) {
            std::cout << "s SATISFIABLE\n";
            if (options.print_model) {
                print_model(result.assignment);
            }
            if (options.check_model && !dpll::model_satisfies(formula, result.assignment)) {
                std::cerr << "model check failed\n";
                return 2;
            }
        } else {
            std::cout << "s UNSATISFIABLE\n";
        }

        if (options.print_stats) {
            const double decisions_per_sec = elapsed > 0.0 ? result.stats.decisions / elapsed : 0.0;
            const double propagations_per_sec = elapsed > 0.0 ? result.stats.propagations / elapsed : 0.0;
            std::cout << std::fixed << std::setprecision(3)
                      << "c decisions " << result.stats.decisions << '\n'
                      << "c propagations " << result.stats.propagations << '\n'
                      << "c pure_literals " << result.stats.pure_literals << '\n'
                      << "c conflicts " << result.stats.conflicts << '\n'
                      << "c elapsed_ms " << elapsed * 1000.0 << '\n'
                      << "c decisions_per_sec " << decisions_per_sec << '\n'
                      << "c propagations_per_sec " << propagations_per_sec << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        usage();
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
