/**
 * @file parts.c
 * @brief Count, take, check and write the parts of a run, one on each line.
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <csv.h>
#include <logger.h>
#include <strutils.h>
#include "checkpoint_fields.h"
#include "messages.h"
#include "parts.h"

/**
 * The room for the number of a part: a size_t of 64 bits has at most 20 digits.
 */
#define CHECKPOINT_NUMBER_SIZE 24

/** {@inheritdoc} */
size_t checkpoint_count_parts(const char *text) {
  size_t count = 0;
  const char *line = text;
  while (line[0] != '\0') {
    // The line of a part begins with a digit, and that of a value doesn't.
    if (line[0] >= '0' && line[0] <= '9') {
      count++;
    }
    size_t length = strcspn(line, "\n");
    line = &line[length + 1];
  }
  return count;
}

/**
 * Tell what is wrong with the line of a part.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file, for the numbers of its run.
 * @param const struct csv_record *record
 *   The line's cells; NULL when it couldn't be read.
 * @param size_t *part_out
 *   Receives the number of the part when the line is right.
 *
 * @return const char*
 *   What is wrong, for a message; NULL when the line is right.
 */
static const char *check_line(const struct checkpoint *checkpoint, const struct csv_record *record, size_t *part_out) {
  if (record == NULL) {
    return "isn't one of comma-separated values, or the memory is missing";
  }
  size_t part = 0;
  if (record->field_count == 0 || st_parse_size(record->fields[0], record->lengths[0], &part) != 0) {
    return "doesn't begin with the number of a part";
  }
  if (part >= checkpoint->part_count) {
    return "has a part that the run doesn't have";
  }
  if (checkpoint->is_written[part] != 0) {
    return "has a part for the second time";
  }
  if (record->field_count - 1 > checkpoint->max_cell_count) {
    return "has more cells than a part of the run";
  }
  *part_out = part;
  return NULL;
}

/**
 * Take a part from its line in the file.
 *
 * @param const struct checkpoint_reading *reading
 *   Where the part goes.
 * @param const struct csv_record *record
 *   The line's cells; NULL when it couldn't be read.
 *
 * @return const char*
 *   NULL on success; otherwise what is wrong with the line, for a message.
 */
static const char *take_part(const struct checkpoint_reading *reading, const struct csv_record *record) {
  size_t part = 0;
  const char *wrong_thing = check_line(reading->checkpoint, record, &part);
  if (wrong_thing != NULL) {
    return wrong_thing;
  }
  // The first field is the number of the part.
  if (reading->taker(part, &record->fields[1], record->field_count - 1, reading->context) != 0) {
    return "has cells that the run can't have written";
  }
  reading->checkpoint->is_written[part] = 1;
  return NULL;
}

/**
 * Log what is wrong with a line of a file.
 *
 * @param const char *path
 *   The path of the file.
 * @param size_t line_number
 *   The number of the line, from 1.
 * @param const char *wrong_thing
 *   What take_part() gave.
 */
static void log_wrong_line(const char *path, size_t line_number, const char *wrong_thing) {
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(path, CHECKPOINT_PATH_LENGTH);
  int length = snprintf(message, sizeof(message), "cannot go on with '%s': its line %zu %s.", shown_path, line_number, wrong_thing);
  logger_log(LOGGER_ERROR, "checkpoint", message, length);
}

/** {@inheritdoc} */
int checkpoint_take_parts(const struct checkpoint_reading *reading, const struct checkpoint_run *run, const char *lines) {
  // Each value has a line above them.
  size_t line_number = run->value_count;
  const char *line = lines;
  while (line[0] != '\0') {
    line_number++;
    size_t length = strcspn(line, "\n");
    struct csv_record *record = csv_parse_record(line, length, NULL);
    const char *wrong_thing = take_part(reading, record);
    csv_record_destroy(record);
    if (wrong_thing != NULL) {
      log_wrong_line(run->path, line_number, wrong_thing);
      return 1;
    }
    line = &line[length + 1];
  }
  return 0;
}

/**
 * Tell why the cells of a part can't stand in the file.
 *
 * @param const char *const *cells
 *   The cells.
 * @param size_t cell_count
 *   How many there are.
 *
 * @return const char*
 *   The first reason; NULL when each cell is right.
 */
static const char *check_cells(const char *const *cells, size_t cell_count) {
  if (cells == NULL && cell_count > 0) {
    return "a part has no cells, but a number of them.";
  }
  for (size_t i = 0; i < cell_count; i++) {
    if (cells[i] == NULL) {
      return "a cell of a part is missing.";
    }
    // Only a line end says that a part is complete.
    if (strchr(cells[i], '\n') != NULL) {
      return "a cell of a part has a line break.";
    }
  }
  return NULL;
}

/** {@inheritdoc} */
const char *checkpoint_check_part(const struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count) {
  if (part >= checkpoint->part_count) {
    return "the run doesn't have the part that was added.";
  }
  if (checkpoint->is_written[part] != 0) {
    return "a part was added for the second time.";
  }
  if (cell_count > checkpoint->max_cell_count) {
    return "a part has more cells than the run allows.";
  }
  return check_cells(cells, cell_count);
}

/** {@inheritdoc} */
int checkpoint_write_part(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count) {
  char number[CHECKPOINT_NUMBER_SIZE];
  (void)snprintf(number, sizeof(number), "%zu", part); // The room fits every number.
  checkpoint->line[0] = number;
  for (size_t i = 0; i < cell_count; i++) {
    checkpoint->line[i + 1] = cells[i];
  }

  errno = 0;
  if (csv_write_record(checkpoint->stream, NULL, checkpoint->line, cell_count + 1) != 0) {
    return 1;
  }
  return (fflush(checkpoint->stream) == 0) ? 0 : 1;
}
