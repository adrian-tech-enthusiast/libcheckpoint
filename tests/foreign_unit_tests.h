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
 * @file foreign_unit_tests.h
 * @brief Tests the files that a run can't go on with: those of another run, and those that no
 *   run has written.
 */

#ifndef FOREIGN_UNIT_TESTS_H
#define FOREIGN_UNIT_TESTS_H

/**
 * Run the tests of the files that a run can't go on with.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed, otherwise EXIT_FAILURE.
 */
int run_foreign_unit_tests(void);

#endif // FOREIGN_UNIT_TESTS_H
