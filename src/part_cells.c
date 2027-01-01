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
 * @file part_cells.c
 * @brief Collect the cells of one part, whatever they are, and add the part when it is complete.
 */

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <allocator.h>
#include <str_buffer.h>
#include <str_number.h>
#include "../include/checkpoint_parts.h"
#include "error.h"
#include "parts.h"

/**
 * The first room for the cells, which grows when it has to: enough for a name and a few numbers.
 */
#define FIRST_CAPACITY 128

/**
 * What stands behind each cell while the part is collected. No cell can have it inside.
 */
#define CELL_END "\n"

/** {@inheritdoc} */
struct checkpoint_part checkpoint_part_start(struct checkpoint *checkpoint, size_t number) {
  struct checkpoint_part part = {.checkpoint = checkpoint, .number = number, .status = CHECKPOINT_OK};
  if (checkpoint != NULL) {
    // The buffer remembers that its memory was missing, and gives no text then.
    part.cells = str_buffer_create(FIRST_CAPACITY);
  }
  return part;
}

/**
 * Tell whether a part still takes cells.
 *
 * @param const struct checkpoint_part *part
 *   The part, or NULL.
 *
 * @return bool
 *   True when it was started, isn't finished, and no cell of it was refused; otherwise false.
 */
static bool can_take_cell(const struct checkpoint_part *part) {
  return part != NULL && part->checkpoint != NULL && part->status == CHECKPOINT_OK;
}

/** {@inheritdoc} */
void checkpoint_part_add_text(struct checkpoint_part *part, const char *text) {
  if (!can_take_cell(part)) {
    return;
  }
  const struct checkpoint_cells cell = {.cells = &text, .cell_count = 1};
  part->refusal = checkpoint_internal_check_cells(&cell);
  if (part->refusal != NULL) {
    part->status = CHECKPOINT_BAD_ARGUMENT;
    return;
  }
  str_buffer_append(part->cells, text);
  str_buffer_append(part->cells, CELL_END);
  part->cell_count++;
}

/** {@inheritdoc} */
void checkpoint_part_add_size(struct checkpoint_part *part, size_t number) {
  char text[STR_SIZE_TEXT_SIZE];
  str_write_size(number, text);
  checkpoint_part_add_text(part, text);
}

/** {@inheritdoc} */
void checkpoint_part_add_double(struct checkpoint_part *part, double value) {
  if (!can_take_cell(part)) {
    return;
  }
  if (!isfinite(value)) {
    part->status = CHECKPOINT_NOT_FINITE;
    part->refusal = "a number of a part isn't finite";
    return;
  }
  char text[STR_DOUBLE_TEXT_SIZE];
  str_write_double(value, text);
  checkpoint_part_add_text(part, text);
}

/**
 * Add a part whose cells stand in one text.
 *
 * @param const struct checkpoint_part *part
 *   The part. No cell of it was refused.
 * @param char *text
 *   Its cells, each with CELL_END behind it, which becomes a zero byte. NULL when there was no
 *   memory for them.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   The answer of checkpoint_add(), or CHECKPOINT_NO_MEMORY.
 */
static enum checkpoint_status add_collected_cells(const struct checkpoint_part *part, char *text, struct checkpoint_error *error) {
  const char **cells = allocator_allocate(part->cell_count + 1, sizeof(*cells));
  if (cells == NULL || text == NULL) {
    allocator_free(cells);
    return checkpoint_internal_refuse_memory(error);
  }
  char *rest = text;
  for (size_t i = 0; i < part->cell_count; i++) {
    size_t length = strcspn(rest, CELL_END);
    rest[length] = '\0';
    cells[i] = rest;
    rest = &rest[length + 1];
  }
  enum checkpoint_status status = checkpoint_add(part->checkpoint, part->number, cells, part->cell_count, error);
  allocator_free(cells);
  return status;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_part_finish(struct checkpoint_part *part, struct checkpoint_error *error) {
  if (part == NULL || part->checkpoint == NULL) {
    return checkpoint_internal_refuse(error, CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, "checkpoint_part_finish() needs a part that was started with an open file");
  }
  char *text = str_buffer_finish(&part->cells);
  enum checkpoint_status status = part->status;
  if (status == CHECKPOINT_OK) {
    status = add_collected_cells(part, text, error);
  } else {
    status = checkpoint_internal_refuse(error, status, CHECKPOINT_STEP_NONE, part->refusal);
  }
  allocator_free(text);

  // From here on it is like a part that was never started.
  *part = (struct checkpoint_part){.checkpoint = NULL};
  return status;
}
