# OpenDIADS-RTE -- minimal standalone build (R-9).
# One static library, enable_testing(), one add_test per golden + the negative harness.
# No install/package config (R-9: no consumer in Phase 1).
#
# The P0 batches land source by source; every target below is guarded so a partially
# populated tree still configures. Delete the guards as the batches complete.
cmake_minimum_required(VERSION 3.16)
# The DEVELOPMENT version (D60). It moves as the code does and is NOT the release identity:
# a release is the git TAG, which is a snapshot of a moment. The two are deliberately
# separate paces -- a firmware team pins the tag, a developer reads the VERSION.
#
# This is also NOT the image format version. `ODI_BC_VERSION` (include/opendiads_bc.h) moves
# when the byte layout changes; this moves when the C library's behaviour does. D57 rules
# that three numbers stay independent; this is the C-surface one.
project(opendiads_rte VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 90)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

# A consumer needs to be able to record WHICH C library it was built against. Generated into
# the build tree (never the source tree) so the single source stays CMake's VERSION.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opendiads_version.h"
"/* Generated from project(opendiads_rte VERSION) -- do not edit. */
#ifndef OPENDIADS_VERSION_H
#define OPENDIADS_VERSION_H
#define OPENDIADS_VERSION_STRING \"${PROJECT_VERSION}\"
#define OPENDIADS_VERSION_MAJOR ${PROJECT_VERSION_MAJOR}
#define OPENDIADS_VERSION_MINOR ${PROJECT_VERSION_MINOR}
#define OPENDIADS_VERSION_PATCH ${PROJECT_VERSION_PATCH}
#endif
")
include_directories(${CMAKE_CURRENT_BINARY_DIR})

add_library(opendiads_rte STATIC
  src/vm.c
  src/sched.c
  src/hal.c
  src/ring.c
)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  # The R-2 leg-1 flags, applied to the library itself so `cmake .. && make` is honest.
  target_compile_options(opendiads_rte PRIVATE
    -std=c89 -pedantic -Wall -Wextra -Werror)
endif()

enable_testing()

# The test runner is shared by every golden case.
add_executable(run_golden tests/run_golden.c)
target_link_libraries(run_golden opendiads_rte)

set(GOLDEN_CASES
  g001_if_while
  g002_signal_io
)

foreach(case ${GOLDEN_CASES})
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/${case}.hex)
    add_test(NAME ${case}
      COMMAND run_golden
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/${case}.hex
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/${case}.in
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/${case}.expected)
  endif()
endforeach()

# g003 twice: one pass is the control (5), two passes prove the D32 persistence (10).
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g003_multi_pass.hex)
  add_test(NAME g003_multi_pass_one_pass
    COMMAND run_golden
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g003_multi_pass.hex
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g003_multi_pass.in
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g003_multi_pass_pass1.expected)
  add_test(NAME g003_multi_pass_two_passes
    COMMAND run_golden
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g003_multi_pass.hex
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g003_multi_pass.in
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g003_multi_pass.expected
      --twice)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g001_if_while.hex)
  add_test(NAME g001_breakpoint_stop
    COMMAND run_golden
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g001_if_while.hex
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g001_if_while.in
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g001_if_while.expected
      --breakpoint 4)
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_ring.c)
  add_executable(test_ring tests/test_ring.c)
  target_link_libraries(test_ring opendiads_rte)
  add_test(NAME ring_d35 COMMAND test_ring)
endif()

add_executable(test_load_rules tests/test_load_rules.c)
target_link_libraries(test_load_rules opendiads_rte)
add_test(NAME load_rules_negative_set COMMAND test_load_rules)

# gneg_checksum: the corrupted image MUST be rejected in the rule-6 slot (0x86).
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/gneg_checksum.hex)
  add_test(NAME gneg_checksum_rejected
    COMMAND run_golden
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/gneg_checksum.hex
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g001_if_while.in
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/g001_if_while.expected)
  set_tests_properties(gneg_checksum_rejected PROPERTIES
    PASS_REGULAR_EXPRESSION "load rejected: 0x86")
endif()

# The assembler is host-only (R-4).
add_executable(asm tools/asm.c)