# DPLL SAT Solver

This project is a compact C++20 implementation of a DPLL SAT solver with DIMACS CNF parsing, model validation, a solver CLI, and a benchmark CLI.

I kept the implementation deliberately small: clauses are stored in STL vectors, assignments are rolled back with a trail, and the search uses classic DPLL steps rather than adding CDCL machinery that was not needed for this project.

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

The project is written for C++20 and modern CMake. The CMake file uses `-O2` for Release builds on GCC and Clang because it gave stable local benchmark numbers without changing solver behavior.

## Solve DIMACS CNF

```sh
./build/dpll_solve examples/simple_sat.cnf --model --stats --check
./build/dpll_solve examples/simple_unsat.cnf --stats
```

The solver prints `s SATISFIABLE` or `s UNSATISFIABLE`. With `--model`, it prints a DIMACS-style `v ... 0` assignment. With `--check`, it verifies the returned model against the original formula before exiting successfully.

## Benchmarks

```sh
./build/dpll_bench --suite sudoku,nqueens,3sat --repeat 10 --csv results/bench.csv --seed 1
```

The benchmark runner generates:

- a 9x9 Sudoku exact-cover style CNF,
- an 11-Queens CNF,
- a seeded random 3-SAT CNF.

It writes one row per run plus p50 and p95 summary rows. The committed `results/bench.csv` was produced from a local Release run. The all-suite p50 row recorded:

- `166675.452` decisions/s,
- `11632626.969` propagations/s.

Those numbers are hardware and compiler dependent, so I treat the CSV as a reproducible local measurement rather than a universal claim.

## Repository Layout

- `include/dpll/`: public headers for formulas, DIMACS parsing, solving, and versioning.
- `src/`: parser and solver implementation.
- `apps/solve.cpp`: DIMACS solver CLI.
- `bench/bench.cpp`: deterministic benchmark generator and CSV writer.
- `tests/tests.cpp`: assertion-based test executable registered with CTest.
- `examples/`: small SAT and UNSAT DIMACS files.
- `docs/design.md`: implementation notes and design choices.
