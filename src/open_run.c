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
 * @file open_run.c
 * @brief The open run: its memory, which parts it has, how those of its file are read, and how a
 *   new one comes into the file. run_start.c opens it, and run_end.c ends it.
 */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <allocator.h>
#include <csv_record.h>
#include <str_copy.h>
#include "../include/checkpoint_parts.h"
#include "error.h"
#include "open_run.h"
#include "parts.h"

/** {@inheritdoc} */
void checkpoint_internal_free_run(struct checkpoint **checkpoint) {
  allocator_free((*checkpoint)->path);
  allocator_free((*checkpoint)->is_given);
  allocator_free((*checkpoint)->fields);
  allocator_free(*checkpoint);
  *checkpoint = NULL;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_prepare_run(const struct checkpoint_run *run, struct checkpoint **checkpoint_out, struct checkpoint_error *error) {
  *checkpoint_out = NULL;
  struct checkpoint *checkpoint = allocator_allocate(1, sizeof(*checkpoint));
  if (checkpoint == NULL) {
    return checkpoint_internal_refuse_memory(error);
  }
  checkpoint->path = str_copy_text(run->path);
  checkpoint->stream = NULL;
  checkpoint->part_count = run->part_count;
  checkpoint->is_given = allocator_allocate_zeroed(run->part_count, sizeof(*checkpoint->is_given));
  checkpoint->written_count = 0;
  checkpoint->max_cell_count = run->max_cell_count;
  checkpoint->fields = allocator_allocate(run->max_cell_count + 1, sizeof(*checkpoint->fields));
  checkpoint_internal_clear_error(&checkpoint->write_error);
  if (checkpoint->path == NULL || checkpoint->is_given == NULL || checkpoint->fields == NULL) {
    checkpoint_internal_free_run(&checkpoint);
    return checkpoint_internal_refuse_memory(error);
  }
  *checkpoint_out = checkpoint;
  return CHECKPOINT_OK;
}

/**
 * Tell why a part of the file isn't one that the run can have written.
 *
 * @param const struct checkpoint *checkpoint
 *   The open run.
 * @param const struct checkpoint_part *part
 *   The part.
 *
 * @return const char*
 *   What is wrong with its line, for a sentence; NULL when the part is right.
 */
static const char* check_read_part(const struct checkpoint *checkpoint, const struct checkpoint_part *part) {
  if (part->number >= checkpoint->part_count) {
    return "has a part that the run doesn't have";
  }
  if (checkpoint->is_given[part->number]) {
    return "has a part for the second time";
  }
  if (part->cell_count > checkpoint->max_cell_count) {
    return "has more cells than a part of the run";
  }
  return NULL;
}

/**
 * Hand a part of the file to the caller, and mark it.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 * @param const struct checkpoint_part *part
 *   The part.
 * @param size_t line
 *   The number of its line.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when the caller has taken the part, CHECKPOINT_WRONG_FORM, or
 *   CHECKPOINT_CALLBACK_FAILED.
 */
static enum checkpoint_status hand_over_part(const struct checkpoint_reading *reading, const struct checkpoint_part *part, size_t line, struct checkpoint_error *error) {
  struct checkpoint *checkpoint = reading->checkpoint;
  const char *wrong_thing = check_read_part(checkpoint, part);
  if (wrong_thing != NULL) {
    return checkpoint_internal_refuse_line(error, CHECKPOINT_WRONG_FORM, line, wrong_thing);
  }
  enum checkpoint_status status = reading->take_part(part->number, part->cells, part->cell_count, reading->context);
  if (status != CHECKPOINT_OK) {
    return checkpoint_internal_refuse_line(error, CHECKPOINT_CALLBACK_FAILED, line, "has cells that the run can't have written");
  }
  checkpoint->is_given[part->number] = true;
  checkpoint->written_count++;
  return CHECKPOINT_OK;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_read_parts(const struct checkpoint_reading *reading, const char *lines, struct checkpoint_error *error) {
  // Each value has a line above them.
  struct checkpoint_line line = {.number = reading->run->value_count, .text = lines};
  while (line.text[0] != '\0') {
    line.number++;
    line.length = strcspn(line.text, "\n");
    struct checkpoint_part part;
    struct csv_record *record = NULL;
    enum checkpoint_status status = checkpoint_internal_read_part(&line, &part, &record, error);
    if (status == CHECKPOINT_OK) {
      status = hand_over_part(reading, &part, line.number, error);
    }
    csv_record_destroy(&record);
    if (status != CHECKPOINT_OK) {
      return status;
    }
    line.text = &line.text[line.length + 1];
  }
  return CHECKPOINT_OK;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_repeat_write_error(const struct checkpoint *checkpoint, struct checkpoint_error *error) {
  if (error != NULL) {
    *error = checkpoint->write_error;
  }
  return checkpoint->write_error.status;
}

/** {@inheritdoc} */
bool checkpoint_has_part(const struct checkpoint *checkpoint, size_t part) {
  return checkpoint != NULL && part < checkpoint->part_count && checkpoint->is_given[part];
}

/**
 * Tell why a part can't be added.
 *
 * @param const struct checkpoint *checkpoint
 *   The open run, or NULL.
 * @param const struct checkpoint_part *part
 *   The part.
 *
 * @return const char*
 *   The reason; NULL when the part is right.
 */
static const char* check_new_part(const struct checkpoint *checkpoint, const struct checkpoint_part *part) {
  if (checkpoint == NULL) {
    return "checkpoint_add() needs an open file";
  }
  if (part->number >= checkpoint->part_count) {
    return "the run doesn't have the part that was added";
  }
  if (checkpoint->is_given[part->number]) {
    return "a part was added for the second time";
  }
  if (part->cell_count > checkpoint->max_cell_count) {
    return "a part has more cells than the run allows";
  }
  return checkpoint_internal_check_cells(part);
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_add(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count, struct checkpoint_error *error) {
  const struct checkpoint_part new_part = {.number = part, .cells = cells, .cell_count = cell_count};
  const char *refusal = check_new_part(checkpoint, &new_part);
  if (refusal != NULL) {
    return checkpoint_internal_refuse(error, CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, refusal);
  }

  // The caller has the part, whatever becomes of its line.
  checkpoint->is_given[part] = true;

  // Behind a piece of a line, no part could be read again.
  if (checkpoint->write_error.status == CHECKPOINT_OK) {
    enum checkpoint_status status = checkpoint_internal_write_part(checkpoint->stream, &new_part, checkpoint->fields, &checkpoint->write_error);
    checkpoint->written_count += (status == CHECKPOINT_OK) ? 1 : 0;
  }
  return checkpoint_internal_repeat_write_error(checkpoint, error);
}
