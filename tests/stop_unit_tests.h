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
 * @file stop_unit_tests.h
 * @brief Tests whole runs that are stopped or killed.
 */

#ifndef STOP_UNIT_TESTS_H
#define STOP_UNIT_TESTS_H

/**
 * Run the tests of whole runs: one that is stopped after each number of parts, and one
 * whose program is killed at random moments, some hundred times. Both end with the same
 * bits as a run without a stop.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed, otherwise EXIT_FAILURE.
 */
int run_stop_unit_tests(void);

#endif // STOP_UNIT_TESTS_H
