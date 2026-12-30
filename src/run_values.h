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
 * @file run_values.h
 * @brief Check a run, and write and compare the values at the top of its file.
 */

#ifndef RUN_VALUES_H
#define RUN_VALUES_H

#include "../include/checkpoint.h"

/**
 * Check whether a run can have a file.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return int
 *   0 when the run is right; otherwise 1, with the reason logged.
 */
int checkpoint_internal_check_run(const struct checkpoint_run *run);

/**
 * Make the lines at the top of a file.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return char*
 *   The lines, which the caller frees; NULL when the memory is missing.
 */
char* checkpoint_internal_make_first_lines(const struct checkpoint_run *run);

/**
 * Compare the values at the top of a file with those of the run.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *text
 *   The complete lines of the file.
 *
 * @return const char*
 *   The lines behind the values; NULL when a value is another one, with the difference logged.
 */
const char* checkpoint_internal_compare_values(const struct checkpoint_run *run, const char *text);

#endif // RUN_VALUES_H
