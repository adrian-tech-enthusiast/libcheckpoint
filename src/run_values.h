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

#include "../include/checkpoint_run.h"
#include "../include/checkpoint_status_codes.h"

/**
 * Check whether a run can have a file.
 *
 * @param const struct checkpoint_run *run
 *   The run, or NULL.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when the run is right; otherwise CHECKPOINT_BAD_ARGUMENT.
 */
enum checkpoint_status checkpoint_internal_check_run(const struct checkpoint_run *run, struct checkpoint_error *error);

/**
 * Make the lines at the top of a file.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return char*
 *   The lines, which the caller frees; NULL when there is not enough memory.
 */
char* checkpoint_internal_make_first_lines(const struct checkpoint_run *run);

/**
 * Compare the values at the top of a file with those of the run.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *text
 *   The complete lines of the file.
 * @param const char **part_lines_out
 *   Receives the lines behind the values, on success only.
 * @param struct checkpoint_error *error
 *   Receives the first difference. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when they are the same; otherwise CHECKPOINT_OTHER_RUN.
 */
enum checkpoint_status checkpoint_internal_compare_values(const struct checkpoint_run *run, const char *text, const char **part_lines_out, struct checkpoint_error *error);

#endif // RUN_VALUES_H
