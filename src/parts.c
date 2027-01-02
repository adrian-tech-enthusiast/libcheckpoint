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
 * @file parts.c
 * @brief The line of a part: check its cells and write it, read it again, and count the lines.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <csv.h>
#include <file_status_codes.h>
#include <str_number.h>
#include <str_rule_exceptions.h>
#include "error.h"
#include "parts.h"

/**
 * What a sentence says in front of libcsv's reason.
 */
#define UNREADABLE "can't be read: "

_Static_assert(sizeof(UNREADABLE) + CSV_REASON_SIZE <= CHECKPOINT_REASON_SIZE, "libcheckpoint needs room for a reason of libcsv");

/** {@inheritdoc} */
const char* checkpoint_internal_check_cells(const struct checkpoint_cells *part) {
  if (part->cells == NULL && part->cell_count > 0) {
    return "a part has no cells, but a number of them";
  }
  for (size_t i = 0; i < part->cell_count; i++) {
    if (part->cells[i] == NULL) {
      return "a cell of a part is missing";
    }

    // Only a line end says that a part is complete.
    if (strchr(part->cells[i], '\n') != NULL) {
      return "a cell of a part has a line break";
    }
  }
  return NULL;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_write_part(FILE *stream, const struct checkpoint_cells *part, const char **fields, struct checkpoint_error *error) {
  char number[STR_SIZE_TEXT_SIZE];
  str_write_size(part->number, number);
  fields[0] = number;
  for (size_t i = 0; i < part->cell_count; i++) {
    fields[i + 1] = part->cells[i];
  }
  int system_error = 0;
  enum csv_status csv_status = csv_write_record(stream, NULL, fields, part->cell_count + 1, &system_error);
  fields[0] = NULL; // The number ends with this function.
  if (csv_status != CSV_OK) {
    return checkpoint_internal_refuse_system(error, CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_WRITE, FILE_WRITE_FAILED, system_error);
  }
  if (fflush(stream) != 0) {
    return checkpoint_internal_refuse_system(error, CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_WRITE, FILE_WRITE_FAILED, errno);
  }
  return CHECKPOINT_OK;
}

/**
 * Read the number at the start of a part's line, in the only form that the library writes:
 * digits without a zero in front, and then a comma or the line end.
 *
 * @param const char *line
 *   The line with its line end, and everything behind it.
 * @param size_t *part_out
 *   Receives the number, when there is one.
 *
 * @return bool
 *   True for a number. False when the line isn't that of a part.
 */
static bool has_part_number(const char *line, size_t *part_out) {
  size_t length = strcspn(line, ",\n");
  return str_parse_plain_size(line, length, part_out) == STR_OK;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_read_part(const struct checkpoint_line *line, struct checkpoint_cells *part_out, struct csv_record **record_out, struct checkpoint_error *error) {
  *record_out = NULL;
  size_t number = 0;
  if (!has_part_number(line->text, &number)) {
    return checkpoint_internal_refuse_line(error, CHECKPOINT_WRONG_FORM, line->number, "doesn't begin with the number of a part");
  }
  struct csv_error csv_error;
  enum csv_status csv_status = csv_parse_record(line->text, line->length, NULL, record_out, &csv_error);
  if (csv_status == CSV_NO_MEMORY) {
    return checkpoint_internal_refuse_memory(error);
  }
  if (csv_status != CSV_OK) {
    char reason[CHECKPOINT_REASON_SIZE];
    str_format_text(reason, sizeof(reason), UNREADABLE "%s", csv_error.reason);
    return checkpoint_internal_refuse_line(error, CHECKPOINT_WRONG_FORM, line->number, reason);
  }
  part_out->number = number;
  part_out->cells = &(*record_out)->fields[1];
  part_out->cell_count = (*record_out)->field_count - 1;
  return CHECKPOINT_OK;
}

/** {@inheritdoc} */
size_t checkpoint_internal_count_parts(const char *text) {
  size_t count = 0;
  const char *line = text;
  while (line[0] != '\0') {
    size_t part = 0;
    if (has_part_number(line, &part)) {
      count++;
    }
    size_t length = strcspn(line, "\n");
    line = &line[length + 1];
  }
  return count;
}
