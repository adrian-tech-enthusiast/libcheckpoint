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
 * @file run_values.c
 * @brief Check a run, and write and compare the values at the top of its file.
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strutils.h>
#include "messages.h"
#include "run_values.h"

/**
 * What stands between the name of a value and its text.
 */
#define CHECKPOINT_SEPARATOR ": "

/**
 * The room for the first lines before they need more: enough for a few short values.
 */
#define CHECKPOINT_FIRST_CAPACITY 256

/**
 * Tell why a name can't stand in the file.
 *
 * @param const char *name
 *   The name of a value.
 *
 * @return const char*
 *   What is wrong with the value, for a message; NULL when the name is right.
 */
static const char* check_name(const char *name) {
  if (st_is_empty(name)) {
    return "has an empty name";
  }

  // The line of a part begins with a digit.
  if (st_is_digit(name[0])) {
    return "has a name that begins with a digit";
  }
  if (strchr(name, ':') != NULL) {
    return "has a colon in its name";
  }
  if (strchr(name, '\n') != NULL) {
    return "has a line break in its name";
  }
  return NULL;
}

/**
 * Tell why a value can't stand in the file.
 *
 * @param const struct checkpoint_value *value
 *   The value.
 *
 * @return const char*
 *   What is wrong with it, for a message; NULL when the value is right.
 */
static const char* check_value(const struct checkpoint_value *value) {
  if (value->name == NULL) {
    return "has no name";
  }
  if (value->text == NULL) {
    return "has no text";
  }
  if (strchr(value->text, '\n') != NULL) {
    return "has a line break in its text";
  }
  return check_name(value->name);
}

/**
 * Check whether each value of a run can stand in the file.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return int
 *   0 when each one can; otherwise 1, with the reason of the first one logged.
 */
static int check_values(const struct checkpoint_run *run) {
  for (size_t i = 0; i < run->value_count; i++) {
    const char *wrong_thing = check_value(&run->values[i]);
    if (wrong_thing != NULL) {
      char reason[CHECKPOINT_MESSAGE_SIZE];
      (void)snprintf(reason, sizeof(reason), "value %zu of the run %s.", i + 1, wrong_thing); // The room fits every reason.
      checkpoint_internal_log_reason(reason);
      return 1;
    }
  }
  return 0;
}

/**
 * Tell why a run is refused before its values are looked at.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return const char*
 *   The reason; NULL when all of it is there, and its numbers are right.
 */
static const char* check_fields(const struct checkpoint_run *run) {
  if (run == NULL || run->path == NULL) {
    return "there is no run, or it has no path.";
  }
  if (run->values == NULL || run->value_count == 0) {
    return "the run has no value that tells it from another one.";
  }
  if (run->part_count == 0) {
    return "the run has no parts.";
  }

  // The line of a part has its number too.
  if (run->max_cell_count == SIZE_MAX) {
    return "a part has more cells than fit into the memory.";
  }
  return NULL;
}

/** {@inheritdoc} */
int checkpoint_internal_check_run(const struct checkpoint_run *run) {
  const char *reason = check_fields(run);
  if (reason != NULL) {
    checkpoint_internal_log_reason(reason);
    return 1;
  }
  return check_values(run);
}

/** {@inheritdoc} */
char* checkpoint_internal_make_first_lines(const struct checkpoint_run *run) {
  struct st_buffer *buffer = st_buffer_create(CHECKPOINT_FIRST_CAPACITY);
  for (size_t i = 0; i < run->value_count; i++) {
    // The buffer remembers a piece for which the memory was missing, and gives no text then.
    (void)st_buffer_append(buffer, run->values[i].name);
    (void)st_buffer_append(buffer, CHECKPOINT_SEPARATOR);
    (void)st_buffer_append(buffer, run->values[i].text);
    (void)st_buffer_append(buffer, "\n");
  }
  char *text = st_buffer_take_text(buffer);
  st_buffer_destroy(buffer);
  return text;
}

/**
 * Find the text of a value in its line.
 *
 * @param const struct checkpoint_value *value
 *   The value, for its name.
 * @param const char *line
 *   The line, and everything behind it.
 *
 * @return const char*
 *   What stands behind the name; NULL when the line is of another value.
 */
static const char* find_value_text(const struct checkpoint_value *value, const char *line) {
  const char *separator = st_text_after(line, value->name);
  return st_text_after(separator, CHECKPOINT_SEPARATOR);
}

/**
 * Log that the file has another text for a value.
 *
 * @param const char *path
 *   The path of the file.
 * @param const struct checkpoint_value *value
 *   The value of the run.
 * @param const char *text
 *   The text in the file, and everything behind it.
 * @param size_t length
 *   The length of the text.
 */
static void log_other_text(const char *path, const struct checkpoint_value *value, const char *text, size_t length) {
  char name[CHECKPOINT_NAME_SIZE];
  char file_text[CHECKPOINT_TEXT_SIZE];
  char run_text[CHECKPOINT_TEXT_SIZE];

  // A text that is too long loses its end.
  (void)st_copy_start(value->name, SIZE_MAX, name, sizeof(name));
  (void)st_copy_start(text, length, file_text, sizeof(file_text));
  (void)st_copy_start(value->text, SIZE_MAX, run_text, sizeof(run_text));
  char difference[CHECKPOINT_MESSAGE_SIZE];

  // The room is enough for a name and two texts of the greatest length.
  (void)snprintf(difference, sizeof(difference), " is from another run: its '%s' is '%s', and not '%s'.", name, file_text, run_text);
  checkpoint_internal_log_about_file(path, difference);
}

/**
 * Log that the file has no line for a value where it should stand.
 *
 * @param const char *path
 *   The path of the file.
 * @param const struct checkpoint_value *value
 *   The value of the run.
 */
static void log_missing_value(const char *path, const struct checkpoint_value *value) {
  char name[CHECKPOINT_NAME_SIZE];
  (void)st_copy_start(value->name, SIZE_MAX, name, sizeof(name)); // A name that is too long loses its end.
  char difference[CHECKPOINT_MESSAGE_SIZE];

  // The room is enough for a name of the greatest length.
  (void)snprintf(difference, sizeof(difference), " is from another run: it has no value '%s' at this place.", name);
  checkpoint_internal_log_about_file(path, difference);
}

/**
 * Compare a line at the top of a file with a value of the run.
 *
 * @param const struct checkpoint_value *value
 *   The value.
 * @param const char *line
 *   The line, and everything behind it.
 * @param const char *path
 *   The path of the file, for the message.
 *
 * @return int
 *   0 when they are the same; otherwise 1, with the difference logged.
 */
static int compare_value(const struct checkpoint_value *value, const char *line, const char *path) {
  const char *text = find_value_text(value, line);
  if (text == NULL) {
    log_missing_value(path, value);
    return 1;
  }

  size_t length = strcspn(text, "\n");
  if (!st_is_same_text(text, length, value->text)) {
    log_other_text(path, value, text, length);
    return 1;
  }
  return 0;
}

/** {@inheritdoc} */
const char* checkpoint_internal_compare_values(const struct checkpoint_run *run, const char *text) {
  const char *line = text;
  for (size_t i = 0; i < run->value_count; i++) {
    if (compare_value(&run->values[i], line, run->path) != 0) {
      return NULL;
    }

    // It was the same, so it has its line end.
    size_t length = strcspn(line, "\n");
    line = &line[length + 1];
  }
  return line;
}
