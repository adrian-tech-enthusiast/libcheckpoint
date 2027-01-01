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
 * @file part_numbers.c
 * @brief Write and read a part that has numbers alone, so that each one comes back as it was.
 */

#include <stdbool.h>
#include <stddef.h>
#include <str_number.h>
#include "../include/checkpoint_parts.h"
#include "error.h"
#include "open_run.h"

/** {@inheritdoc} */
enum checkpoint_status checkpoint_add_doubles(struct checkpoint *checkpoint, size_t part, const double *values, size_t value_count, struct checkpoint_error *error) {
  if (checkpoint == NULL || (values == NULL && value_count > 0)) {
    return checkpoint_internal_refuse(error, CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, "checkpoint_add_doubles() needs an open file and the numbers of the part");
  }

  // A count that is too large mustn't read behind the array.
  if (value_count > checkpoint->max_cell_count) {
    return checkpoint_internal_refuse(error, CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, "a part has more numbers than the run allows cells");
  }
  struct checkpoint_part new_part = checkpoint_part_start(checkpoint, part);
  for (size_t i = 0; i < value_count; i++) {
    checkpoint_part_add_double(&new_part, values[i]);
  }
  return checkpoint_part_finish(&new_part, error);
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_read_doubles(const char *const *cells, size_t cell_count, double *values_out, size_t value_count) {
  bool has_cells = cells != NULL || cell_count == 0;
  bool has_room = values_out != NULL || value_count == 0;
  if (!has_cells || !has_room) {
    return CHECKPOINT_BAD_ARGUMENT;
  }
  if (cell_count != value_count) {
    return CHECKPOINT_WRONG_FORM;
  }

  // Look at each cell first: a part that is refused leaves the array as it was.
  for (size_t i = 0; i < cell_count; i++) {
    double value = 0.0;
    if (str_parse_double(cells[i], &value) != STR_OK) {
      return CHECKPOINT_WRONG_FORM;
    }
  }
  for (size_t i = 0; i < cell_count; i++) {
    (void)str_parse_double(cells[i], &values_out[i]); // It was read above.
  }
  return CHECKPOINT_OK;
}
