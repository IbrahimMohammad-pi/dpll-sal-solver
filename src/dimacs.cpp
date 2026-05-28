#include "dpll/dimacs.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace dpll {
namespace {

bool is_comment_or_blank(const std::string& line) {
    const auto first = line.find_first_not_of(" \t\r\n");
    return first == std::string::npos || line[first] == 'c';
}

int parse_int_token(const std::string& token, int line_number) {
    char* end = nullptr;
    const long value = std::strtol(token.c_str(), &end, 10);
    if (*end != '\0') {
        throw std::runtime_error("DIMACS line " + std::to_string(line_number) +
                                 ": expected integer literal, got '" + token + "'");
    }
    if (value < -2147483647L || value > 2147483647L) {
        throw std::runtime_error("DIMACS line " + std::to_string(line_number) +
                                 ": literal is outside int range");
    }
    return static_cast<int>(value);
}

}

Formula parse_dimacs(std::istream& input) {
    Formula formula;
    Clause current;
    bool saw_header = false;
    int expected_clauses = -1;
    std::string line;
    int line_number = 0;

    while (std::getline(input, line)) {
        ++line_number;
        if (is_comment_or_blank(line)) {
            continue;
        }

        std::istringstream words(line);
        std::string first;
        words >> first;

        if (first == "p") {
            if (saw_header) {
                throw std::runtime_error("DIMACS line " + std::to_string(line_number) +
                                         ": duplicate problem header");
            }

            std::string format;
            words >> format >> formula.variable_count >> expected_clauses;
            if (!words || format != "cnf" || formula.variable_count < 0 || expected_clauses < 0) {
                throw std::runtime_error("DIMACS line " + std::to_string(line_number) +
                                         ": expected 'p cnf <variables> <clauses>'");
            }

            std::string extra;
            if (words >> extra) {
                throw std::runtime_error("DIMACS line " + std::to_string(line_number) +
                                         ": unexpected data after problem header");
            }
            saw_header = true;
            continue;
        }

        if (!saw_header) {
            throw std::runtime_error("DIMACS line " + std::to_string(line_number) +
                                     ": clause appears before problem header");
        }

        std::string token = first;
        while (true) {
            const int literal = parse_int_token(token, line_number);
            if (literal == 0) {
                formula.clauses.push_back(std::move(current));
                current = Clause{};
            } else {
                const int variable = literal < 0 ? -literal : literal;
                if (variable == 0 || variable > formula.variable_count) {
                    throw std::runtime_error("DIMACS line " + std::to_string(line_number) +
                                             ": literal variable is outside declared range");
                }
                current.literals.push_back(literal);
            }

            if (!(words >> token)) {
                break;
            }
        }
    }

    if (!saw_header) {
        throw std::runtime_error("DIMACS input is missing a problem header");
    }
    if (!current.literals.empty()) {
        throw std::runtime_error("DIMACS input ended before a clause terminator");
    }
    if (static_cast<int>(formula.clauses.size()) != expected_clauses) {
        throw std::runtime_error("DIMACS declared " + std::to_string(expected_clauses) +
                                 " clauses but parsed " +
                                 std::to_string(formula.clauses.size()));
    }

    return formula;
}

Formula parse_dimacs_file(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("failed to open DIMACS file: " + path);
    }
    return parse_dimacs(file);
}

}
