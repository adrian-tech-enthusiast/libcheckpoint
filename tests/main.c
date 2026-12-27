/**
 * @file main.c
 * @brief Runs all tests of the library.
 */

#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_counter.h>
#include <test.h>
#include "checkpoint_unit_tests.h"
#include "end_unit_tests.h"
#include "lock_unit_tests.h"
#include "memory_unit_tests.h"
#include "start_unit_tests.h"
#include "stop_unit_tests.h"

/**
 * Count the blocks that are in use: a unit_test_block_counter.
 *
 * @param const void *context
 *   The counter.
 *
 * @return size_t
 *   Their number.
 */
static size_t count_blocks(const void *context) {
  return allocator_counter_blocks(context);
}

/**
 * Run all tests, and check after each group that no block is left.
 *
 * @return int
 *   EXIT_SUCCESS when every test passed, otherwise EXIT_FAILURE.
 */
int main(void) {
  // The counter has to stay as long as the program uses memory.
  static struct allocator_counter counter;
  int counter_status = allocator_counter_start(&counter, NULL);
  if (counter_status != 0) {
    return unit_test_report("allocator_counter_start()", 0, "the counter can't be started");
  }
  const struct allocator counting_allocator = allocator_counter_functions(&counter);
  int set_status = allocator_set(&counting_allocator);
  if (set_status != 0) {
    return unit_test_report("allocator_set()", 0, "the counter can't give the memory");
  }

  static const struct unit_test_group groups[] = {
    {"the single calls", run_checkpoint_unit_tests},
    {"the starts", run_start_unit_tests},
    {"the ends", run_end_unit_tests},
    {"the locks", run_lock_unit_tests},
    {"the runs with a stop", run_stop_unit_tests},
  };
  int group_status = unit_test_run_groups(groups, sizeof(groups) / sizeof(groups[0]), count_blocks, &counter);
  int memory_status = run_memory_unit_tests(&counter);
  return (group_status == EXIT_SUCCESS && memory_status == EXIT_SUCCESS) ? EXIT_SUCCESS : EXIT_FAILURE;
}
