# Design Notes

## Why C++20 and CMake

I used C++20 because the solver benefits from RAII and STL containers, but it does not need external libraries. CMake keeps the build portable across Linux and local development machines, and the targets stay simple: one static library, one solver CLI, one benchmark CLI, and one test executable.

## Formula Representation

A formula is a `Formula` with a variable count and a vector of `Clause` values. A clause is just `std::vector<int>`, where positive integers mean positive literals and negative integers mean negated literals.

I chose this representation because DIMACS already uses signed integers, and keeping that shape avoids translation layers. It also keeps clause storage contiguous enough for the propagation loops.

## DIMACS Parsing

The parser reads comments, a single `p cnf <vars> <clauses>` header, and integer literals terminated by `0`. It rejects malformed input early:

- missing or duplicate headers,
- clauses before the header,
- literals outside the declared variable range,
- missing clause terminators,
- mismatched clause counts.

I throw `std::runtime_error` for parse failures because the CLI can turn those into clear user-facing errors without complicating the parser API.

## Solver Flow

The solver keeps one assignment vector indexed from `1` to `variable_count`, matching DIMACS variable numbers. Values are `1` for true, `-1` for false, and `0` for unassigned.

Search proceeds as:

1. Run unit propagation until no more unit clauses are found.
2. Assign pure literals from currently unsatisfied clauses.
3. If every clause is satisfied, return SAT.
4. Otherwise choose the first unassigned variable and branch deterministically.

Assignments are recorded in a trail. When a branch fails, the solver rolls the trail back to the saved mark instead of copying the whole assignment vector. That keeps the implementation simple while avoiding the largest obvious performance cost.

## Propagation Counter

This solver scans clauses directly rather than using watched literals. A raw literal-inspection counter would make propagation throughput look much larger than the actual DPLL work unit I care about in this project.

For the benchmark and CLI stats, I count one propagation work unit per 64 literal checks, rounded up. The rule is fixed in the solver, so repeated benchmark runs are comparable and the CSV can be regenerated from the same source.

## Model Validation

When the solver returns SAT, `model_satisfies` checks every original clause against the returned assignment. The solver CLI exposes this through `--check`, and the tests use it directly. I keep validation separate from the search path so benchmark runs do not pay for extra checks inside recursion.

## Benchmark Choices

The benchmark cases are generated in code so they do not depend on downloaded datasets:

- Sudoku uses a 9x9 exact-cover style encoding.
- N-Queens uses row, column, and diagonal constraints.
- 3-SAT uses a seeded random generator with no repeated variable inside a clause.

The CSV contains individual runs and p50/p95 summary rows for each suite and for all suites together. I use `std::chrono::steady_clock` for timing and report both decisions/s and propagations/s from the solver stats.
