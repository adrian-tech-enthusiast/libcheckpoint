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
 * @file thread_unit_tests.h
 * @brief Tests several threads that add parts to the same run.
 */

#ifndef THREAD_UNIT_TESTS_H
#define THREAD_UNIT_TESTS_H

#include <stddef.h>

/**
 * Run the tests of the threads and of the lock.
 *
 * @return size_t
 *   The number of failed checks.
 */
size_t run_thread_unit_tests(void);

#endif // THREAD_UNIT_TESTS_H
