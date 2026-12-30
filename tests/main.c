/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file main.c
 * @brief Runs all tests of the library.
 */

#include <stdlib.h>
#include <allocator_counter.h>
#include <test.h>
#include "argument_unit_tests.h"
#include "cut_unit_tests.h"
#include "disk_unit_tests.h"
#include "end_unit_tests.h"
#include "foreign_unit_tests.h"
#include "lock_unit_tests.h"
#include "long_path_unit_tests.h"
#include "memory_unit_tests.h"
#include "part_unit_tests.h"
#include "race_unit_tests.h"
#include "start_unit_tests.h"
#include "stop_unit_tests.h"
#include "test_files.h"
#include "unreadable_unit_tests.h"

/**
 * Run each group. None may leave a block of memory or an open file.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed; otherwise EXIT_FAILURE.
 */
static int run_groups(void) {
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
    {"the programs in the middle of a call", run_race_unit_tests},
    {"the messages with a long path", run_long_path_unit_tests},
    {"the runs with a stop", run_stop_unit_tests},
    {"the functions without memory", run_memory_unit_tests},
  };
  const struct allocator_counter *counter = allocator_counter_of_program();
  return unit_test_run_groups(groups, sizeof(groups) / sizeof(groups[0]), allocator_counter_blocks_of_context, counter);
}

/**
 * Run all tests in a folder of their own, in which no file may stay.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed; otherwise EXIT_FAILURE.
 */
int main(void) {
  struct allocator_counter *counter = allocator_counter_of_program();
  if (allocator_counter_install(counter) != 0) {
    (void)unit_test_report("the counter", 0, "stands before malloc()"); // The program ends with a failure anyway.
    return EXIT_FAILURE;
  }
  if (unit_test_enter_folder("build") != 0) {
    return EXIT_FAILURE;
  }
  int status = run_groups();
  test_files_clear(); // The last test's file.
  int folder_status = unit_test_leave_folder();
  return (folder_status == 0) ? status : EXIT_FAILURE;
}
