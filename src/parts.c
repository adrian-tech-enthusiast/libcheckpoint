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

#include <stdio.h>
#include <string.h>
#include <csv.h>
#include <strutils.h>
#include "messages.h"
#include "parts.h"

/**
 * The room for the number of a part: a size_t of 64 bits has at most 20 digits.
 */
#define CHECKPOINT_NUMBER_SIZE 24

/**
 * What stands in front of libcsv's reason for one line. The file has a number of its own for
 * the line.
 */
#define CHECKPOINT_CSV_LINE "line 1: "

/**
 * What a message says in front of that reason.
 */
#define CHECKPOINT_UNREADABLE "can't be read: "

/** {@inheritdoc} */
const char* checkpoint_internal_check_cells(const struct checkpoint_part *part) {
  if (part->cells == NULL && part->cell_count > 0) {
    return "a part has no cells, but a number of them.";
  }
  for (size_t i = 0; i < part->cell_count; i++) {
    if (part->cells[i] == NULL) {
      return "a cell of a part is missing.";
    }

    // Only a line end says that a part is complete.
    if (strchr(part->cells[i], '\n') != NULL) {
      return "a cell of a part has a line break.";
    }
  }
  return NULL;
}

/** {@inheritdoc} */
int checkpoint_internal_write_part(FILE *stream, const struct checkpoint_part *part, const char **fields) {
  char number[CHECKPOINT_NUMBER_SIZE];
  (void)snprintf(number, sizeof(number), "%zu", part->number); // The room fits every number.
  fields[0] = number;
  for (size_t i = 0; i < part->cell_count; i++) {
    fields[i + 1] = part->cells[i];
  }
  int write_status = csv_write_record(stream, NULL, fields, part->cell_count + 1);
  fields[0] = NULL; // The number ends with this function.
  if (write_status != 0) {
    return 1;
  }
  return (fflush(stream) == 0) ? 0 : 1;
}

/** {@inheritdoc} */
void checkpoint_internal_log_wrong_line(const struct checkpoint_line *line, const char *wrong_thing) {
  char behind[CHECKPOINT_MESSAGE_SIZE];
  (void)snprintf(behind, sizeof(behind), ": its line %zu %s.", line->number, wrong_thing); // The room fits every reason.
  checkpoint_internal_log_failure("cannot go on with ", line->path, behind);
}

/**
 * Read the number at the start of a part's line, in the only form that the library writes:
 * digits without a zero in front, and then a comma or the line end.
 *
 * @param const char *line
 *   The line with its line end, and everything behind it.
 * @param size_t *part_out
 *   Receives the number, on success only.
 *
 * @return int
 *   0 on success; 1 when the line isn't that of a part.
 */
static int read_part_number(const char *line, size_t *part_out) {
  size_t length = strcspn(line, ",\n");
  enum st_number_status status = st_parse_plain_size(line, length, part_out);
  return (status == ST_NUMBER_READ) ? 0 : 1;
}

/**
 * Read the fields of a line.
 *
 * @param const struct checkpoint_line *line
 *   The line.
 *
 * @return struct csv_record*
 *   The number and the cells, which csv_record_destroy() frees; NULL on failure, with the
 *   reason logged.
 */
static struct csv_record* read_fields(const struct checkpoint_line *line) {
  char reason[CSV_REASON_SIZE];
  struct csv_record *record = csv_parse_record(line->text, line->length, NULL, reason);
  if (record != NULL) {
    return record;
  }

  // Missing memory comes without a line.
  const char *reason_after_line = st_text_after(reason, CHECKPOINT_CSV_LINE);
  const char *shown_reason = (reason_after_line != NULL) ? reason_after_line : reason;
  char wrong_thing[sizeof(CHECKPOINT_UNREADABLE) + CSV_REASON_SIZE];
  (void)snprintf(wrong_thing, sizeof(wrong_thing), CHECKPOINT_UNREADABLE "%s", shown_reason); // The room fits every reason.
  checkpoint_internal_log_wrong_line(line, wrong_thing);
  return NULL;
}

/** {@inheritdoc} */
struct csv_record* checkpoint_internal_read_part(const struct checkpoint_line *line, struct checkpoint_part *part_out) {
  size_t number = 0;
  if (read_part_number(line->text, &number) != 0) {
    checkpoint_internal_log_wrong_line(line, "doesn't begin with the number of a part");
    return NULL;
  }
  struct csv_record *record = read_fields(line);
  if (record == NULL) {
    return NULL;
  }
  part_out->number = number;
  part_out->cells = &record->fields[1];
  part_out->cell_count = record->field_count - 1;
  return record;
}

/** {@inheritdoc} */
size_t checkpoint_internal_count_parts(const char *text) {
  size_t count = 0;
  const char *line = text;
  while (line[0] != '\0') {
    size_t part = 0;
    if (read_part_number(line, &part) == 0) {
      count++;
    }
    size_t length = strcspn(line, "\n");
    line = &line[length + 1];
  }
  return count;
}
