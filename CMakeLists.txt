cmake_minimum_required(VERSION 3.25)

project(
    dpll_sat_solver
    VERSION 1.0.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(dpll STATIC
    src/dimacs.cpp
    src/solver.cpp
    src/version.cpp
)
target_include_directories(dpll PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_features(dpll PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(dpll PRIVATE /W4 /permissive-)
else()
    target_compile_options(dpll PRIVATE -Wall -Wextra -Wpedantic $<$<CONFIG:Release>:-O2>)
endif()

add_executable(dpll_solve apps/solve.cpp)
target_link_libraries(dpll_solve PRIVATE dpll)

add_executable(dpll_bench bench/bench.cpp)
target_link_libraries(dpll_bench PRIVATE dpll)

enable_testing()
add_executable(dpll_tests tests/tests.cpp)
target_link_libraries(dpll_tests PRIVATE dpll)
add_test(NAME dpll_tests COMMAND dpll_tests)
