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
 * @file test_run.c
 * @brief The two runs of the tests, and the functions that take their parts.
 */

#include <stdio.h>
#include <string.h>
#include "checked_files.h"
#include "test_run.h"

/**
 * What the short run depends on.
 */
static const struct checkpoint_value short_values[] = {{"seed", "7"}};

/**
 * What the wide run depends on.
 */
static const struct checkpoint_value wide_values[] = {{"seed", "7"}, {"input", "a.txt: line 3"}};

/** {@inheritdoc} */
const struct checkpoint_run short_run = {.path = TEST_PATH, .values = short_values, .value_count = 1, .part_count = SHORT_PART_COUNT, .max_cell_count = 1, .lock = CHECKPOINT_LOCK_NEEDED};

/** {@inheritdoc} */
const struct checkpoint_run wide_run = {.path = TEST_PATH, .values = wide_values, .value_count = 2, .part_count = WIDE_PART_COUNT, .max_cell_count = WIDE_CELL_LIMIT, .lock = CHECKPOINT_LOCK_NEEDED};

/** {@inheritdoc} */
enum checkpoint_status test_run_take_any(size_t part, const char *const *cells, size_t cell_count, void *context) {
  (void)part;
  (void)cells;
  (void)cell_count;
  (void)context;
  return CHECKPOINT_OK;
}

/**
 * Keep the cells of a part: a checkpoint_take_function. It refuses a first cell "refused", and
 * cells that are longer than its room.
 *
 * @param size_t part
 *   The part.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 * @param void *context
 *   The struct taken_parts.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when the part was taken; otherwise CHECKPOINT_WRONG_FORM.
 */
static enum checkpoint_status keep_part(size_t part, const char *const *cells, size_t cell_count, void *context) {
  struct taken_parts *parts = context;
  if (cell_count > 0 && strcmp(cells[0], "refused") == 0) {
    return CHECKPOINT_WRONG_FORM;
  }
  char *text = parts->cells[part];
  size_t length = 0;
  text[0] = '\0';
  for (size_t i = 0; i < cell_count; i++) {
    size_t room = CELLS_SIZE - length;
    size_t cell_length = (size_t)snprintf(&text[length], room, "%s|", cells[i]);
    if (cell_length >= room) {
      return CHECKPOINT_WRONG_FORM;
    }
    length += cell_length;
  }
  parts->count++;
  return CHECKPOINT_OK;
}

/** {@inheritdoc} */
struct checkpoint* test_run_start_short(void) {
  checked_files_clear();
  return checkpoint_create(&short_run, NULL);
}

/** {@inheritdoc} */
struct checkpoint* test_run_resume_short(struct checkpoint_error *error) {
  return checkpoint_resume(&short_run, test_run_take_any, NULL, error);
}

/** {@inheritdoc} */
struct checkpoint* test_run_start_wide(void) {
  checked_files_clear();
  return checkpoint_create(&wide_run, NULL);
}

/** {@inheritdoc} */
struct checkpoint* test_run_resume_wide(struct taken_parts *parts, struct checkpoint_error *error) {
  return checkpoint_resume(&wide_run, keep_part, parts, error);
}

/** {@inheritdoc} */
const char* test_run_long_cell(void) {
  static char cell[LONG_CELL_LENGTH + 1];
  memset(cell, 'x', LONG_CELL_LENGTH);
  return cell;
}
