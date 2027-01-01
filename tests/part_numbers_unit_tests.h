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
 * @file part_numbers_unit_tests.h
 * @brief Tests a part that has numbers alone: how it is written, and how it is read again.
 */

#ifndef PART_NUMBERS_UNIT_TESTS_H
#define PART_NUMBERS_UNIT_TESTS_H

#include <stddef.h>

/**
 * Run the tests of a part that has numbers alone.
 *
 * @return size_t
 *   The number of failed checks.
 */
size_t run_part_numbers_unit_tests(void);

#endif // PART_NUMBERS_UNIT_TESTS_H
