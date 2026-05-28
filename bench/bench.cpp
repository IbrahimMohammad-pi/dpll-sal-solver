#include "dpll/solver.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

struct Options {
    std::vector<std::string> suites{"sudoku", "nqueens", "3sat"};
    int repeat = 10;
    std::string csv_path = "results/bench.csv";
    std::uint32_t seed = 1;
};

struct Instance {
    std::string suite;
    std::string name;
    dpll::Formula formula;
};

struct Row {
    std::string suite;
    std::string instance;
    int run = 0;
    int vars = 0;
    int clauses = 0;
    bool satisfiable = false;
    std::uint64_t decisions = 0;
    std::uint64_t propagations = 0;
    std::uint64_t pure_literals = 0;
    std::uint64_t conflicts = 0;
    double elapsed_ms = 0.0;
    double decisions_per_sec = 0.0;
    double propagations_per_sec = 0.0;
};

void add_clause(dpll::Formula& formula, std::vector<int> literals) {
    formula.clauses.push_back(dpll::Clause{std::move(literals)});
}

std::vector<std::string> split_suites(const std::string& text) {
    std::vector<std::string> suites;
    std::stringstream stream(text);
    std::string item;
    while (std::getline(stream, item, ',')) {
        if (!item.empty()) {
            suites.push_back(item);
        }
    }
    return suites;
}

Options parse_options(int argc, char** argv) {
    Options options;
    for (int index = 1; index < argc; ++index) {
        const std::string arg = argv[index];
        auto read_value = [&](const std::string& name) -> std::string {
            if (index + 1 >= argc) {
                throw std::runtime_error("missing value for " + name);
            }
            return argv[++index];
        };

        if (arg == "--suite") {
            options.suites = split_suites(read_value(arg));
        } else if (arg == "--repeat") {
            options.repeat = std::stoi(read_value(arg));
        } else if (arg == "--csv") {
            options.csv_path = read_value(arg);
        } else if (arg == "--seed") {
            options.seed = static_cast<std::uint32_t>(std::stoul(read_value(arg)));
        } else {
            throw std::runtime_error("unexpected argument: " + arg);
        }
    }

    if (options.repeat <= 0) {
        throw std::runtime_error("--repeat must be positive");
    }
    if (options.suites.empty()) {
        throw std::runtime_error("--suite must name at least one suite");
    }
    return options;
}

dpll::Formula make_nqueens(int size) {
    dpll::Formula formula;
    formula.variable_count = size * size;
    auto var = [size](int row, int col) { return row * size + col + 1; };

    for (int row = 0; row < size; ++row) {
        std::vector<int> row_clause;
        for (int col = 0; col < size; ++col) {
            row_clause.push_back(var(row, col));
        }
        add_clause(formula, row_clause);

        for (int a = 0; a < size; ++a) {
            for (int b = a + 1; b < size; ++b) {
                add_clause(formula, {-var(row, a), -var(row, b)});
            }
        }
    }

    for (int col = 0; col < size; ++col) {
        for (int a = 0; a < size; ++a) {
            for (int b = a + 1; b < size; ++b) {
                add_clause(formula, {-var(a, col), -var(b, col)});
            }
        }
    }

    for (int r1 = 0; r1 < size; ++r1) {
        for (int c1 = 0; c1 < size; ++c1) {
            for (int r2 = r1 + 1; r2 < size; ++r2) {
                for (int c2 = 0; c2 < size; ++c2) {
                    if (std::abs(r1 - r2) == std::abs(c1 - c2)) {
                        add_clause(formula, {-var(r1, c1), -var(r2, c2)});
                    }
                }
            }
        }
    }

    return formula;
}

dpll::Formula make_random_3sat(int variables, int clauses, std::mt19937& rng) {
    dpll::Formula formula;
    formula.variable_count = variables;
    std::uniform_int_distribution<int> variable_pick(1, variables);
    std::bernoulli_distribution sign_pick(0.5);

    for (int clause_index = 0; clause_index < clauses; ++clause_index) {
        std::vector<int> literals;
        while (static_cast<int>(literals.size()) < 3) {
            int literal = variable_pick(rng);
            if (sign_pick(rng)) {
                literal = -literal;
            }
            bool duplicate_variable = false;
            for (const int existing : literals) {
                if (std::abs(existing) == std::abs(literal)) {
                    duplicate_variable = true;
                }
            }
            if (!duplicate_variable) {
                literals.push_back(literal);
            }
        }
        add_clause(formula, literals);
    }

    return formula;
}

int sudoku9_var(int row, int col, int value) {
    return row * 81 + col * 9 + value + 1;
}

dpll::Formula make_sudoku_9x9() {
    dpll::Formula formula;
    formula.variable_count = 729;

    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            std::vector<int> at_least_one;
            for (int value = 0; value < 9; ++value) {
                at_least_one.push_back(sudoku9_var(row, col, value));
            }
            add_clause(formula, at_least_one);
            for (int a = 0; a < 9; ++a) {
                for (int b = a + 1; b < 9; ++b) {
                    add_clause(formula, {-sudoku9_var(row, col, a), -sudoku9_var(row, col, b)});
                }
            }
        }
    }

    for (int unit = 0; unit < 9; ++unit) {
        for (int value = 0; value < 9; ++value) {
            for (int a = 0; a < 9; ++a) {
                for (int b = a + 1; b < 9; ++b) {
                    add_clause(formula, {-sudoku9_var(unit, a, value), -sudoku9_var(unit, b, value)});
                    add_clause(formula, {-sudoku9_var(a, unit, value), -sudoku9_var(b, unit, value)});
                }
            }
        }
    }

    for (int box_row = 0; box_row < 3; ++box_row) {
        for (int box_col = 0; box_col < 3; ++box_col) {
            for (int value = 0; value < 9; ++value) {
                std::vector<std::pair<int, int>> cells;
                for (int dr = 0; dr < 3; ++dr) {
                    for (int dc = 0; dc < 3; ++dc) {
                        cells.push_back({box_row * 3 + dr, box_col * 3 + dc});
                    }
                }
                for (std::size_t a = 0; a < cells.size(); ++a) {
                    for (std::size_t b = a + 1; b < cells.size(); ++b) {
                        add_clause(formula, {-sudoku9_var(cells[a].first, cells[a].second, value),
                                             -sudoku9_var(cells[b].first, cells[b].second, value)});
                    }
                }
            }
        }
    }

    return formula;
}

std::vector<Instance> make_instances(const Options& options) {
    std::vector<Instance> instances;
    std::mt19937 rng(options.seed);

    for (const std::string& suite : options.suites) {
        if (suite == "sudoku") {
            instances.push_back({"sudoku", "9x9-open", make_sudoku_9x9()});
        } else if (suite == "nqueens") {
            instances.push_back({"nqueens", "n11", make_nqueens(11)});
        } else if (suite == "3sat") {
            instances.push_back({"3sat", "v56-c360", make_random_3sat(56, 360, rng)});
        } else {
            throw std::runtime_error("unknown suite: " + suite);
        }
    }

    return instances;
}

double percentile(std::vector<double> values, double point) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const double index = (values.size() - 1) * point;
    const auto lower = static_cast<std::size_t>(index);
    const auto upper = std::min(lower + 1, values.size() - 1);
    const double fraction = index - static_cast<double>(lower);
    return values[lower] * (1.0 - fraction) + values[upper] * fraction;
}

void write_row(std::ostream& output, const Row& row) {
    output << row.suite << ','
           << row.instance << ','
           << row.run << ','
           << row.vars << ','
           << row.clauses << ','
           << (row.satisfiable ? "SAT" : "UNSAT") << ','
           << row.decisions << ','
           << row.propagations << ','
           << row.pure_literals << ','
           << row.conflicts << ','
           << std::fixed << std::setprecision(3) << row.elapsed_ms << ','
           << std::setprecision(3) << row.decisions_per_sec << ','
           << std::setprecision(3) << row.propagations_per_sec << '\n';
}

void write_csv(const std::string& path, const std::vector<Row>& rows) {
    std::ofstream output(path);
    if (!output) {
        throw std::runtime_error("failed to open CSV path: " + path);
    }

    output << "suite,instance,run,vars,clauses,satisfiable,decisions,propagations,"
              "pure_literals,conflicts,elapsed_ms,decisions_per_sec,propagations_per_sec\n";
    for (const Row& row : rows) {
        write_row(output, row);
    }

    std::vector<std::string> groups{"all", "sudoku", "nqueens", "3sat"};
    for (const std::string& group : groups) {
        std::vector<double> decision_rates;
        std::vector<double> propagation_rates;
        for (const Row& row : rows) {
            if (group == "all" || row.suite == group) {
                decision_rates.push_back(row.decisions_per_sec);
                propagation_rates.push_back(row.propagations_per_sec);
            }
        }
        if (decision_rates.empty()) {
            continue;
        }

        Row p50;
        p50.suite = group;
        p50.instance = "p50";
        p50.decisions_per_sec = percentile(decision_rates, 0.50);
        p50.propagations_per_sec = percentile(propagation_rates, 0.50);
        write_row(output, p50);

        Row p95;
        p95.suite = group;
        p95.instance = "p95";
        p95.decisions_per_sec = percentile(decision_rates, 0.95);
        p95.propagations_per_sec = percentile(propagation_rates, 0.95);
        write_row(output, p95);
    }
}

}

int main(int argc, char** argv) {
    try {
        const Options options = parse_options(argc, argv);
        const std::vector<Instance> instances = make_instances(options);
        std::vector<Row> rows;

        for (const Instance& instance : instances) {
            for (int run = 1; run <= options.repeat; ++run) {
                const auto start = std::chrono::steady_clock::now();
                const dpll::SolveResult result = dpll::solve(instance.formula);
                const auto stop = std::chrono::steady_clock::now();
                const double elapsed = std::chrono::duration<double>(stop - start).count();

                if (result.satisfiable && !dpll::model_satisfies(instance.formula, result.assignment)) {
                    throw std::runtime_error("benchmark model check failed for " + instance.name);
                }

                Row row;
                row.suite = instance.suite;
                row.instance = instance.name;
                row.run = run;
                row.vars = instance.formula.variable_count;
                row.clauses = static_cast<int>(instance.formula.clauses.size());
                row.satisfiable = result.satisfiable;
                row.decisions = result.stats.decisions;
                row.propagations = result.stats.propagations;
                row.pure_literals = result.stats.pure_literals;
                row.conflicts = result.stats.conflicts;
                row.elapsed_ms = elapsed * 1000.0;
                row.decisions_per_sec = elapsed > 0.0 ? result.stats.decisions / elapsed : 0.0;
                row.propagations_per_sec = elapsed > 0.0 ? result.stats.propagations / elapsed : 0.0;
                rows.push_back(row);
            }
        }

        write_csv(options.csv_path, rows);
        std::cout << "wrote " << options.csv_path << " with " << rows.size() << " runs\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "usage: dpll_bench [--suite sudoku,nqueens,3sat] [--repeat N] "
                     "[--csv results/bench.csv] [--seed N]\n";
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
