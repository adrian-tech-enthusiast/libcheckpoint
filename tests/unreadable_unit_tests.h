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
 * @file unreadable_unit_tests.h
 * @brief Tests what stands at the path and can't be read as a file of a run.
 */

#ifndef UNREADABLE_UNIT_TESTS_H
#define UNREADABLE_UNIT_TESTS_H

/**
 * Run the tests of what can't be read.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed, otherwise EXIT_FAILURE.
 */
int run_unreadable_unit_tests(void);

#endif // UNREADABLE_UNIT_TESTS_H
