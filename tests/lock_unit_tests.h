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
 * @file lock_unit_tests.h
 * @brief Tests that only one program has the file of a run.
 */

#ifndef LOCK_UNIT_TESTS_H
#define LOCK_UNIT_TESTS_H

/**
 * Run the tests of the locks.
 *
 * @return int
 *   EXIT_SUCCESS when every test passed, otherwise EXIT_FAILURE.
 */
int run_lock_unit_tests(void);

#endif // LOCK_UNIT_TESTS_H
