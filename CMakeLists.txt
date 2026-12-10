# OpenDIADS-RTE -- minimal standalone build (R-9).
# One static library, enable_testing(), one add_test per golden + the negative harness.
# No install/package config (R-9: no consumer in Phase 1).
#
# The P0 batches land source by source; every target below is guarded so a partially
# populated tree still configures. Delete the guards as the batches complete.
cmake_minimum_required(VERSION 3.16)
project(opendiads_rte C)

set(CMAKE_C_STANDARD 90)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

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