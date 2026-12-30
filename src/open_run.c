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

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <allocator.h>
#include <csv.h>
#include <strutils.h>
#include "../include/checkpoint.h"
#include "messages.h"
#include "open_run.h"
#include "parts.h"

/** {@inheritdoc} */
void checkpoint_internal_free_run(struct checkpoint *checkpoint) {
  allocator_free(checkpoint->path);
  allocator_free(checkpoint->is_given);
  allocator_free(checkpoint->fields);
  allocator_free(checkpoint);
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_internal_prepare_run(const struct checkpoint_run *run) {
  struct checkpoint *checkpoint = allocator_allocate(1, sizeof(*checkpoint));
  if (checkpoint == NULL) {
    checkpoint_internal_log_reason("the memory is missing.");
    return NULL;
  }
  checkpoint->path = st_copy_string(run->path);
  checkpoint->stream = NULL;
  checkpoint->part_count = run->part_count;
  checkpoint->is_given = allocator_allocate_zeroed(run->part_count, sizeof(*checkpoint->is_given));
  checkpoint->written_count = 0;
  checkpoint->max_cell_count = run->max_cell_count;
  checkpoint->fields = allocator_allocate(run->max_cell_count + 1, sizeof(*checkpoint->fields));
  checkpoint->is_broken = 0;
  if (checkpoint->path == NULL || checkpoint->is_given == NULL || checkpoint->fields == NULL) {
    checkpoint_internal_log_reason("the memory is missing.");
    checkpoint_internal_free_run(checkpoint);
    return NULL;
  }
  return checkpoint;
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
 *   What is wrong with its line, for a message; NULL when the part is right.
 */
static const char* check_read_part(const struct checkpoint *checkpoint, const struct checkpoint_part *part) {
  if (part->number >= checkpoint->part_count) {
    return "has a part that the run doesn't have";
  }
  if (checkpoint->is_given[part->number] != 0) {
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
 *
 * @return const char*
 *   What is wrong with its line, for a message; NULL when the caller has taken the part.
 */
static const char* hand_over_part(const struct checkpoint_reading *reading, const struct checkpoint_part *part) {
  struct checkpoint *checkpoint = reading->checkpoint;
  const char *wrong_thing = check_read_part(checkpoint, part);
  if (wrong_thing != NULL) {
    return wrong_thing;
  }
  if (reading->take_part(part->number, part->cells, part->cell_count, reading->context) != 0) {
    return "has cells that the run can't have written";
  }
  checkpoint->is_given[part->number] = 1;
  checkpoint->written_count++;
  return NULL;
}

/**
 * Read a line of the file, and hand its part to the caller.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 * @param const struct checkpoint_line *line
 *   The line.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged.
 */
static int read_line(const struct checkpoint_reading *reading, const struct checkpoint_line *line) {
  struct checkpoint_part part;
  struct csv_record *record = checkpoint_internal_read_part(line, &part);
  if (record == NULL) {
    return 1;
  }
  const char *wrong_thing = hand_over_part(reading, &part);
  csv_record_destroy(record);
  if (wrong_thing != NULL) {
    checkpoint_internal_log_wrong_line(line, wrong_thing);
    return 1;
  }
  return 0;
}

/** {@inheritdoc} */
int checkpoint_internal_read_parts(const struct checkpoint_reading *reading, const char *lines) {
  // Each value has a line above them.
  struct checkpoint_line line = {.path = reading->run->path, .number = reading->run->value_count, .text = lines};
  while (line.text[0] != '\0') {
    line.number++;
    line.length = strcspn(line.text, "\n");
    if (read_line(reading, &line) != 0) {
      return 1;
    }
    line.text = &line.text[line.length + 1];
  }
  return 0;
}

/** {@inheritdoc} */
int checkpoint_has_part(const struct checkpoint *checkpoint, size_t part) {
  if (checkpoint == NULL) {
    checkpoint_internal_log_reason("checkpoint_has_part() needs an open file.");
    return 0;
  }
  if (part >= checkpoint->part_count) {
    checkpoint_internal_log_reason("checkpoint_has_part() was asked for a part that the run doesn't have.");
    return 0;
  }
  return checkpoint->is_given[part];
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
    return "checkpoint_add() needs an open file.";
  }
  if (part->number >= checkpoint->part_count) {
    return "the run doesn't have the part that was added.";
  }
  if (checkpoint->is_given[part->number] != 0) {
    return "a part was added for the second time.";
  }
  if (part->cell_count > checkpoint->max_cell_count) {
    return "a part has more cells than the run allows.";
  }
  return checkpoint_internal_check_cells(part);
}

/** {@inheritdoc} */
enum checkpoint_part_status checkpoint_add(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count) {
  const struct checkpoint_part new_part = {.number = part, .cells = cells, .cell_count = cell_count};
  const char *refusal = check_new_part(checkpoint, &new_part);
  if (refusal != NULL) {
    checkpoint_internal_log_reason(refusal);
    return CHECKPOINT_PART_REFUSED;
  }

  // The caller has the part, whatever becomes of its line.
  checkpoint->is_given[part] = 1;

  // The reason was logged when it broke.
  if (checkpoint->is_broken != 0) {
    return CHECKPOINT_PART_NOT_WRITTEN;
  }
  if (checkpoint_internal_write_part(checkpoint->stream, &new_part, checkpoint->fields) != 0) {
    checkpoint_internal_log_system_error("cannot write ", checkpoint->path, errno);
    checkpoint->is_broken = 1;
    return CHECKPOINT_PART_NOT_WRITTEN;
  }
  checkpoint->written_count++;
  return CHECKPOINT_PART_WRITTEN;
}
