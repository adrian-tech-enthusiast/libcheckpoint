/**
 * @file parts.c
 * @brief The line of a part: check a part and write it, count the lines, and read them again.
 */

#include <stdio.h>
#include <string.h>
#include <csv.h>
#include <logger.h>
#include <strutils.h>
#include "messages.h"
#include "open_run.h"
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

/**
 * A line of the file, for the messages about it.
 */
struct part_line {

  /**
   * The path of the file.
   *
   * @var const char *path.
   */
  const char *path;

  /**
   * The number of the line, from 1.
   *
   * @var size_t number.
   */
  size_t number;

  /**
   * The line, and everything behind it.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * How many bytes the line has, without its line end.
   *
   * @var size_t length.
   */
  size_t length;
};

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
static const char* check_cells(const char *const *cells, size_t cell_count) {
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
  if (line[0] == '0' && length > 1) {
    return 1;
  }
  enum st_number_status status = st_parse_size(line, length, part_out);
  return (status == ST_NUMBER_READ) ? 0 : 1;
}

/**
 * Log what is wrong with a line of a file.
 *
 * @param const struct part_line *line
 *   The line.
 * @param const char *wrong_thing
 *   What stands behind the number of the line in the message.
 */
static void log_wrong_line(const struct part_line *line, const char *wrong_thing) {
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(line->path, CHECKPOINT_PATH_LENGTH);
  int length = snprintf(message, sizeof(message), "cannot go on with '%s': its line %zu %s.", shown_path, line->number, wrong_thing);
  logger_log_formatted(LOGGER_ERROR, "checkpoint", message, length);
}

/**
 * Find out which part a line has.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file, for the parts of its run.
 * @param const char *line
 *   The line with its line end, and everything behind it.
 * @param size_t *part_out
 *   Receives the number of the part, on success only.
 *
 * @return const char*
 *   NULL on success; otherwise what is wrong with the line, for a message.
 */
static const char* find_part(const struct checkpoint *checkpoint, const char *line, size_t *part_out) {
  size_t part = 0;
  if (read_part_number(line, &part) != 0) {
    return "doesn't begin with the number of a part";
  }
  if (part >= checkpoint->part_count) {
    return "has a part that the run doesn't have";
  }
  if (checkpoint->is_given[part] != 0) {
    return "has a part for the second time";
  }
  *part_out = part;
  return NULL;
}

/**
 * Read the cells of a line.
 *
 * @param const struct part_line *line
 *   The line.
 *
 * @return struct csv_record*
 *   The cells, which csv_record_destroy() frees; NULL on failure, with the reason logged.
 */
static struct csv_record* read_cells(const struct part_line *line) {
  char reason[CSV_REASON_SIZE];
  struct csv_record *record = csv_parse_record(line->text, line->length, NULL, reason);
  if (record != NULL) {
    return record;
  }
  // Missing memory comes without a line.
  size_t start_length = strlen(CHECKPOINT_CSV_LINE);
  int has_line = strncmp(reason, CHECKPOINT_CSV_LINE, start_length) == 0;
  const char *shown_reason = (has_line != 0) ? &reason[start_length] : reason;
  char wrong_thing[sizeof(CHECKPOINT_UNREADABLE) + CSV_REASON_SIZE];
  (void)snprintf(wrong_thing, sizeof(wrong_thing), CHECKPOINT_UNREADABLE "%s", shown_reason); // The room fits every reason.
  log_wrong_line(line, wrong_thing);
  return NULL;
}

/**
 * Hand the cells of a part to the caller, and mark the part.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 * @param size_t part
 *   The number of the part.
 * @param const struct csv_record *record
 *   The number, and then the cells.
 *
 * @return const char*
 *   NULL on success; otherwise what is wrong with the line, for a message.
 */
static const char* hand_over_cells(const struct checkpoint_reading *reading, size_t part, const struct csv_record *record) {
  struct checkpoint *checkpoint = reading->checkpoint;
  size_t cell_count = record->field_count - 1;
  if (cell_count > checkpoint->max_cell_count) {
    return "has more cells than a part of the run";
  }
  if (reading->take_part(part, &record->fields[1], cell_count, reading->context) != 0) {
    return "has cells that the run can't have written";
  }
  checkpoint->is_given[part] = 1;
  checkpoint->written_count++;
  return NULL;
}

/**
 * Read a part from its line in the file.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 * @param const struct part_line *line
 *   The line.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged.
 */
static int read_part(const struct checkpoint_reading *reading, const struct part_line *line) {
  size_t part = 0;
  const char *wrong_thing = find_part(reading->checkpoint, line->text, &part);
  if (wrong_thing != NULL) {
    log_wrong_line(line, wrong_thing);
    return 1;
  }
  struct csv_record *record = read_cells(line);
  if (record == NULL) {
    return 1;
  }
  wrong_thing = hand_over_cells(reading, part, record);
  csv_record_destroy(record);
  if (wrong_thing != NULL) {
    log_wrong_line(line, wrong_thing);
    return 1;
  }
  return 0;
}

/** {@inheritdoc} */
const char* checkpoint_internal_check_part(const struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count) {
  if (part >= checkpoint->part_count) {
    return "the run doesn't have the part that was added.";
  }
  if (checkpoint->is_given[part] != 0) {
    return "a part was added for the second time.";
  }
  if (cell_count > checkpoint->max_cell_count) {
    return "a part has more cells than the run allows.";
  }
  return check_cells(cells, cell_count);
}

/** {@inheritdoc} */
int checkpoint_internal_write_part(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count) {
  char number[CHECKPOINT_NUMBER_SIZE];
  (void)snprintf(number, sizeof(number), "%zu", part); // The room fits every number.
  checkpoint->line[0] = number;
  for (size_t i = 0; i < cell_count; i++) {
    checkpoint->line[i + 1] = cells[i];
  }

  if (csv_write_record(checkpoint->stream, NULL, checkpoint->line, cell_count + 1) != 0) {
    return 1;
  }
  return (fflush(checkpoint->stream) == 0) ? 0 : 1;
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

/** {@inheritdoc} */
int checkpoint_internal_read_parts(const struct checkpoint_reading *reading, const char *lines) {
  // Each value has a line above them.
  struct part_line line = {.path = reading->run->path, .number = reading->run->value_count, .text = lines};
  while (line.text[0] != '\0') {
    line.number++;
    line.length = strcspn(line.text, "\n");
    if (read_part(reading, &line) != 0) {
      return 1;
    }
    line.text = &line.text[line.length + 1];
  }
  return 0;
}
