#pragma once

#include "dpll/formula.hpp"

#include <iosfwd>
#include <string>

namespace dpll {

Formula parse_dimacs(std::istream& input);
Formula parse_dimacs_file(const std::string& path);

}
