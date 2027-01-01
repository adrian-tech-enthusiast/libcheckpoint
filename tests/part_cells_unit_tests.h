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
 * @file part_cells_unit_tests.h
 * @brief Tests a part whose cells come one by one: texts, counts and numbers.
 */

#ifndef PART_CELLS_UNIT_TESTS_H
#define PART_CELLS_UNIT_TESTS_H

#include <stddef.h>

/**
 * Run the tests of a part that is collected.
 *
 * @return size_t
 *   The number of failed checks.
 */
size_t run_part_cells_unit_tests(void);

#endif // PART_CELLS_UNIT_TESTS_H
