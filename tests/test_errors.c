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
 * @file test_errors.c
 * @brief Compares the error of a refused call with the one that a test expects: each field, and
 *   the whole sentence.
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "test_errors.h"

/** {@inheritdoc} */
struct checkpoint_error test_errors_spoil(void) {
  struct checkpoint_error error;
  memset(&error, 0xFF, sizeof(error));
  return error;
}

/** {@inheritdoc} */
bool test_errors_has(const struct checkpoint_error *error, const char *path, const struct expected_error *expected) {
  char text[CHECKPOINT_ERROR_TEXT_SIZE];
  memset(text, 0xFF, sizeof(text));
  checkpoint_error_text(error, path, text);
  bool is_same_text = (strcmp(text, expected->text) == 0);
  bool is_same_kind = error->status == expected->status && error->step == expected->step;
  bool has_same_numbers = error->line == expected->line && error->system_error == expected->system_error;
  if (is_same_text && is_same_kind && has_same_numbers) {
    return true;
  }
  printf("This error came: %d, %d, line %zu, %d, %s\n", (int)error->status, (int)error->step, error->line, error->system_error, text);
  printf("This was expected: %d, %d, line %zu, %d, %s\n", (int)expected->status, (int)expected->step, expected->line, expected->system_error, expected->text);
  return false;
}

/** {@inheritdoc} */
bool test_errors_is_clear(const struct checkpoint_error *error) {
  static const struct expected_error nothing = {CHECKPOINT_OK, CHECKPOINT_STEP_NONE, 0, 0, ""};
  return test_errors_has(error, NULL, &nothing) && error->reason[0] == '\0';
}
