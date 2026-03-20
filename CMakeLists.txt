cmake_minimum_required(VERSION 3.14)
project(risk_scorer
    VERSION 1.0.0
    DESCRIPTION "High-Performance Risk Scoring Engine for Customs Declarations"
    LANGUAGES C
)

# --------------------------------------------------------------------------
# Compiler settings
# --------------------------------------------------------------------------

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Common warning flags
set(COMMON_C_FLAGS "-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes")

# Release: aggressive optimization
set(CMAKE_C_FLAGS_RELEASE "-O3 -DNDEBUG -march=native ${COMMON_C_FLAGS}")

# Debug: sanitizers and debug info
set(CMAKE_C_FLAGS_DEBUG "-g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer ${COMMON_C_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS_DEBUG "-fsanitize=address,undefined")

# Default to Release if not specified
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")

# --------------------------------------------------------------------------
# Source files
# --------------------------------------------------------------------------

set(LIB_SOURCES
    src/scorer.c
    src/rules.c
    src/parser.c
    src/config.c
    src/hashmap.c
    src/stats.c
)

set(MAIN_SOURCE
    src/main.c
)

set(TEST_SOURCES
    tests/test_main.c
    tests/test_scorer.c
    tests/test_parser.c
    tests/test_hashmap.c
    tests/test_stats.c
)

# --------------------------------------------------------------------------
# Library (static)
# --------------------------------------------------------------------------

add_library(risk_scorer_lib STATIC ${LIB_SOURCES})
target_include_directories(risk_scorer_lib PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(risk_scorer_lib PUBLIC m)

# --------------------------------------------------------------------------
# Main executable
# --------------------------------------------------------------------------

add_executable(risk_scorer ${MAIN_SOURCE})
target_link_libraries(risk_scorer PRIVATE risk_scorer_lib)

# --------------------------------------------------------------------------
# Test executable
# --------------------------------------------------------------------------

add_executable(test_runner ${TEST_SOURCES})
target_include_directories(test_runner PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(test_runner PRIVATE risk_scorer_lib)

# --------------------------------------------------------------------------
# CTest integration
# --------------------------------------------------------------------------

enable_testing()
add_test(NAME unit_tests COMMAND test_runner)

# --------------------------------------------------------------------------
# Install
# --------------------------------------------------------------------------

install(TARGETS risk_scorer DESTINATION bin)
install(FILES config/default_rules.conf DESTINATION etc/risk_scorer)
