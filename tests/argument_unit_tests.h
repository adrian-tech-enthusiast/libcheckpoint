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
 * @file argument_unit_tests.h
 * @brief Tests the runs and the arguments that no function takes.
 */

#ifndef ARGUMENT_UNIT_TESTS_H
#define ARGUMENT_UNIT_TESTS_H

#include <stddef.h>

/**
 * Run the tests of the runs and the arguments that are refused.
 *
 * @return size_t
 *   The number of failed checks.
 */
size_t run_argument_unit_tests(void);

#endif // ARGUMENT_UNIT_TESTS_H
