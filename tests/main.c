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
 * @brief Runs all tests of the library, each group in a folder of its own.
 */

#include <stddef.h>
#include <allocator_counter_groups.h>
#include <test.h>
#include "argument_unit_tests.h"
#include "cut_unit_tests.h"
#include "disk_unit_tests.h"
#include "end_unit_tests.h"
#include "error_unit_tests.h"
#include "foreign_unit_tests.h"
#include "lock_unit_tests.h"
#include "long_path_unit_tests.h"
#include "memory_unit_tests.h"
#include "open_unit_tests.h"
#include "part_cells_unit_tests.h"
#include "part_numbers_unit_tests.h"
#include "part_unit_tests.h"
#include "race_unit_tests.h"
#include "start_unit_tests.h"
#include "stop_unit_tests.h"
#include "thread_unit_tests.h"
#include "unreadable_unit_tests.h"
#include "version_3_unit_tests.h"

/**
 * The groups, in the order in which they run. None may leave a block of memory, an open file or a
 * file in the folder.
 */
static const struct unit_test_group groups[] = {
  {"the errors and their sentences", run_error_unit_tests, NULL},
  {"the arguments", run_argument_unit_tests, "build"},
  {"the parts", run_part_unit_tests, "build"},
  {"the parts that are collected", run_part_cells_unit_tests, "build"},
  {"the parts of numbers", run_part_numbers_unit_tests, "build"},
  {"the threads", run_thread_unit_tests, "build"},
  {"the file of version 3", run_version_3_unit_tests, "build"},
  {"the files that were cut off", run_cut_unit_tests, "build"},
  {"the files of other runs", run_foreign_unit_tests, "build"},
  {"what can't be read", run_unreadable_unit_tests, "build"},
  {"what can't be written", run_disk_unit_tests, "build"},
  {"the starts", run_start_unit_tests, "build"},
  {"the starts with one call", run_open_unit_tests, "build"},
  {"the ends", run_end_unit_tests, "build"},
  {"the locks", run_lock_unit_tests, "build"},
  {"the programs in the middle of a call", run_race_unit_tests, "build"},
  {"the sentences with a long path", run_long_path_unit_tests, "build"},
  {"the runs with a stop", run_stop_unit_tests, "build"},
  {"the functions without memory", run_memory_unit_tests, "build"},
};

/**
 * Run the tests.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed; otherwise EXIT_FAILURE.
 */
int main(void) {
  return allocator_counter_run_groups(groups, sizeof(groups) / sizeof(groups[0]));
}
