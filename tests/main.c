/**
 * @file main.c
 * @brief Runs all tests of the library.
 */

#include <stddef.h>
#include <stdlib.h>
#include <allocator_counter.h>
#include <test.h>
#include "argument_unit_tests.h"
#include "cut_unit_tests.h"
#include "disk_unit_tests.h"
#include "end_unit_tests.h"
#include "foreign_unit_tests.h"
#include "lock_unit_tests.h"
#include "memory_unit_tests.h"
#include "part_unit_tests.h"
#include "start_unit_tests.h"
#include "stop_unit_tests.h"
#include "test_files.h"
#include "unreadable_unit_tests.h"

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
 * Run each group. None may leave a block of memory or an open file.
 *
 * @param struct allocator_counter *counter
 *   The counter, which gives the library its memory.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed; otherwise EXIT_FAILURE.
 */
static int run_groups(struct allocator_counter *counter) {
  static const struct unit_test_group groups[] = {
    {"the arguments", run_argument_unit_tests},
    {"the parts", run_part_unit_tests},
    {"the files that were cut off", run_cut_unit_tests},
    {"the files of other runs", run_foreign_unit_tests},
    {"what can't be read", run_unreadable_unit_tests},
    {"what can't be written", run_disk_unit_tests},
    {"the starts", run_start_unit_tests},
    {"the ends", run_end_unit_tests},
    {"the locks", run_lock_unit_tests},
    {"the runs with a stop", run_stop_unit_tests},
  };
  int group_status = unit_test_run_groups(groups, sizeof(groups) / sizeof(groups[0]), count_blocks, counter);
  int memory_status = run_memory_unit_tests(counter);
  return (group_status == EXIT_SUCCESS && memory_status == EXIT_SUCCESS) ? EXIT_SUCCESS : EXIT_FAILURE;
}

/**
 * Run all tests in a folder of their own, in which no file may stay.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed; otherwise EXIT_FAILURE.
 */
int main(void) {
  // The counter has to stay as long as the program uses memory.
  static struct allocator_counter counter;
  if (allocator_counter_install(&counter) != 0) {
    (void)unit_test_report("the counter", 0, "stands before malloc()"); // The program ends with a failure anyway.
    return EXIT_FAILURE;
  }
  if (unit_test_enter_folder("build") != 0) {
    return EXIT_FAILURE;
  }
  int status = run_groups(&counter);
  test_files_clear(); // The last test's file.
  int folder_status = unit_test_leave_folder();
  return (folder_status == 0) ? status : EXIT_FAILURE;
}
