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
 * @file version_3_unit_tests.h
 * @brief Tests that a file which version 3 has written is one of this version too.
 */

#ifndef VERSION_3_UNIT_TESTS_H
#define VERSION_3_UNIT_TESTS_H

#include <stddef.h>

/**
 * Run the tests with the file of version 3.
 *
 * @return size_t
 *   The number of failed checks.
 */
size_t run_version_3_unit_tests(void);

#endif // VERSION_3_UNIT_TESTS_H
