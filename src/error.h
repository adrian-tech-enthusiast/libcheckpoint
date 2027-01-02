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
 * @file error.h
 * @brief Fill the struct checkpoint_error of a caller.
 */

#ifndef ERROR_H
#define ERROR_H

#include <stddef.h>
#include <file_status_codes.h>
#include "../include/checkpoint_status_codes.h"

/**
 * Say that a call worked: CHECKPOINT_OK, no step, no line, no number of the system and no reason.
 *
 * @param struct checkpoint_error *error
 *   The error. With NULL, nothing is written.
 */
void checkpoint_internal_clear_error(struct checkpoint_error *error);

/**
 * Say why something is refused. The line and the number of the system are 0.
 *
 * @param struct checkpoint_error *error
 *   The error. With NULL, nothing is written.
 * @param enum checkpoint_status status
 *   The kind of the refusal.
 * @param enum checkpoint_step step
 *   What the library was doing.
 * @param const char *reason
 *   What the sentence says behind the path, without a point at its end.
 *
 * @return enum checkpoint_status
 *   The status, as it was given.
 */
enum checkpoint_status checkpoint_internal_refuse(struct checkpoint_error *error, enum checkpoint_status status, enum checkpoint_step step, const char *reason);

/**
 * Say that there is not enough memory.
 *
 * @param struct checkpoint_error *error
 *   The error. With NULL, nothing is written.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_NO_MEMORY.
 */
enum checkpoint_status checkpoint_internal_refuse_memory(struct checkpoint_error *error);

/**
 * Say what is wrong with a line of a file, so that no run can go on with it.
 *
 * @param struct checkpoint_error *error
 *   The error. With NULL, nothing is written.
 * @param enum checkpoint_status status
 *   CHECKPOINT_WRONG_FORM or CHECKPOINT_CALLBACK_FAILED.
 * @param size_t line
 *   The number of the line, from 1.
 * @param const char *reason
 *   What the sentence says behind the number of the line, without a point at its end.
 *
 * @return enum checkpoint_status
 *   The status, as it was given.
 */
enum checkpoint_status checkpoint_internal_refuse_line(struct checkpoint_error *error, enum checkpoint_status status, size_t line, const char *reason);

/**
 * Say what the system has refused, with its number and its own words. Missing memory has the same
 * sentence everywhere, whatever the library was doing.
 *
 * @param struct checkpoint_error *error
 *   The error. With NULL, nothing is written.
 * @param enum checkpoint_status status
 *   The kind of the refusal. With FILE_NO_MEMORY, it is CHECKPOINT_NO_MEMORY all the same.
 * @param enum checkpoint_step step
 *   What the library was doing.
 * @param enum file_status file_status
 *   The answer of libfile.
 * @param int system_error
 *   The number of the system that came with it.
 *
 * @return enum checkpoint_status
 *   The status.
 */
enum checkpoint_status checkpoint_internal_refuse_system(struct checkpoint_error *error, enum checkpoint_status status, enum checkpoint_step step, enum file_status file_status, int system_error);

#endif // ERROR_H
