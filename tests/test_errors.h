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
 * @file test_errors.h
 * @brief Compares the error of a refused call with the one that a test expects: each field, and
 *   the whole sentence.
 */

#ifndef TEST_ERRORS_H
#define TEST_ERRORS_H

#include <stdbool.h>
#include <stddef.h>
#include "../include/checkpoint_status_codes.h"

/**
 * What a refused call has to give.
 */
struct expected_error {

  /**
   * The kind of the refusal.
   *
   * @var enum checkpoint_status status.
   */
  enum checkpoint_status status;

  /**
   * What the library was doing.
   *
   * @var enum checkpoint_step step.
   */
  enum checkpoint_step step;

  /**
   * The line of the file, or 0.
   *
   * @var size_t line.
   */
  size_t line;

  /**
   * The number of the system, or 0.
   *
   * @var int system_error.
   */
  int system_error;

  /**
   * The whole sentence, with the path in it.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * Give an error whose bytes are all 0xFF. So a test sees a field that a call leaves as it was, and
 * a reason without its zero byte.
 *
 * @return struct checkpoint_error
 *   The error.
 */
struct checkpoint_error test_errors_spoil(void);

/**
 * Tell whether an error is the expected one.
 *
 * @param const struct checkpoint_error *error
 *   The error of a call.
 * @param const char *path
 *   The path that the call had, for the sentence. It may be NULL.
 * @param const struct expected_error *expected
 *   What it has to be.
 *
 * @return bool
 *   True when each field and the sentence are right; otherwise false, and both are printed.
 */
bool test_errors_has(const struct checkpoint_error *error, const char *path, const struct expected_error *expected);

/**
 * Tell whether an error says that the call worked.
 *
 * @param const struct checkpoint_error *error
 *   The error of a call.
 *
 * @return bool
 *   True when it has no kind, no step, no line, no number, no reason and no sentence; otherwise
 *   false, and it is printed.
 */
bool test_errors_is_clear(const struct checkpoint_error *error);

#endif // TEST_ERRORS_H
