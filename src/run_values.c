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
#include <str.h>
#include "error.h"
#include "run_values.h"

/**
 * What stands between the name of a value and its text.
 */
#define VALUE_SEPARATOR ": "

/**
 * The room for the first lines before they need more: enough for a few short values.
 */
#define FIRST_CAPACITY 256

/**
 * The room for what a sentence shows of the name of a value: 60 bytes.
 */
#define NAME_SIZE 61

/**
 * The room for what a sentence shows of the text of a value: 160 bytes.
 */
#define TEXT_SIZE 161

_Static_assert(NAME_SIZE + TEXT_SIZE + TEXT_SIZE + sizeof("is from another run: its '' is '', and not ''") <= CHECKPOINT_REASON_SIZE, "libcheckpoint needs room for a name and two texts in a reason");

/**
 * Tell why a name can't stand in the file.
 *
 * @param const char *name
 *   The name of a value.
 *
 * @return const char*
 *   What is wrong with the value, for a sentence; NULL when the name is right.
 */
static const char* check_name(const char *name) {
  if (str_is_empty(name)) {
    return "has an empty name";
  }

  // The line of a part begins with a digit.
  if (str_is_digit(name[0])) {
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
 *   What is wrong with it, for a sentence; NULL when the value is right.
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
 * @param struct checkpoint_error *error
 *   Receives what is wrong with the first one that can't. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when each one can; otherwise CHECKPOINT_BAD_ARGUMENT.
 */
static enum checkpoint_status check_values(const struct checkpoint_run *run, struct checkpoint_error *error) {
  for (size_t i = 0; i < run->value_count; i++) {
    const char *wrong_thing = check_value(&run->values[i]);
    if (wrong_thing != NULL) {
      char reason[CHECKPOINT_REASON_SIZE];
      (void)snprintf(reason, sizeof(reason), "value %zu of the run %s", i + 1, wrong_thing); // It fits.
      return checkpoint_internal_refuse(error, CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, reason);
    }
  }
  return CHECKPOINT_OK;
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
    return "there is no run, or it has no path";
  }
  if (run->values == NULL || run->value_count == 0) {
    return "the run has no value that tells it from another one";
  }
  if (run->part_count == 0) {
    return "the run has no parts";
  }

  // The line of a part has its number too.
  if (run->max_cell_count == SIZE_MAX) {
    return "a part has more cells than fit into the memory";
  }
  if (run->lock != CHECKPOINT_LOCK_NEEDED && run->lock != CHECKPOINT_LOCK_OPTIONAL) {
    return "the run doesn't say whether it needs a lock";
  }
  return NULL;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_check_run(const struct checkpoint_run *run, struct checkpoint_error *error) {
  const char *reason = check_fields(run);
  if (reason != NULL) {
    return checkpoint_internal_refuse(error, CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, reason);
  }
  return check_values(run, error);
}

/** {@inheritdoc} */
char* checkpoint_internal_make_first_lines(const struct checkpoint_run *run) {
  // The buffer remembers a piece for which the memory was missing, and gives no text then.
  struct str_buffer *buffer = str_buffer_create(FIRST_CAPACITY);
  for (size_t i = 0; i < run->value_count; i++) {
    str_buffer_append(buffer, run->values[i].name);
    str_buffer_append(buffer, VALUE_SEPARATOR);
    str_buffer_append(buffer, run->values[i].text);
    str_buffer_append(buffer, "\n");
  }
  return str_buffer_finish(&buffer);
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
  const char *separator = str_text_after(line, value->name);
  return str_text_after(separator, VALUE_SEPARATOR);
}

/**
 * Say that the file has another text for a value.
 *
 * @param const struct checkpoint_value *value
 *   The value of the run.
 * @param const char *text
 *   The text in the file, and everything behind it.
 * @param size_t length
 *   The length of the text.
 * @param struct checkpoint_error *error
 *   Receives the difference. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OTHER_RUN.
 */
static enum checkpoint_status refuse_other_text(const struct checkpoint_value *value, const char *text, size_t length, struct checkpoint_error *error) {
  char name[NAME_SIZE];
  char file_text[TEXT_SIZE];
  char run_text[TEXT_SIZE];

  // A text that is too long loses its end.
  str_copy_text_into(value->name, name, sizeof(name));
  str_copy_characters_into(text, length, file_text, sizeof(file_text));
  str_copy_text_into(value->text, run_text, sizeof(run_text));
  char reason[CHECKPOINT_REASON_SIZE];
  (void)snprintf(reason, sizeof(reason), "is from another run: its '%s' is '%s', and not '%s'", name, file_text, run_text); // It fits.
  return checkpoint_internal_refuse(error, CHECKPOINT_OTHER_RUN, CHECKPOINT_STEP_CHECK, reason);
}

/**
 * Say that the file has no line for a value where it should stand.
 *
 * @param const struct checkpoint_value *value
 *   The value of the run.
 * @param struct checkpoint_error *error
 *   Receives the difference. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OTHER_RUN.
 */
static enum checkpoint_status refuse_missing_value(const struct checkpoint_value *value, struct checkpoint_error *error) {
  char name[NAME_SIZE];
  str_copy_text_into(value->name, name, sizeof(name)); // A name that is too long loses its end.
  char reason[CHECKPOINT_REASON_SIZE];
  (void)snprintf(reason, sizeof(reason), "is from another run: it has no value '%s' at this place", name); // It fits.
  return checkpoint_internal_refuse(error, CHECKPOINT_OTHER_RUN, CHECKPOINT_STEP_CHECK, reason);
}

/**
 * Compare a line at the top of a file with a value of the run.
 *
 * @param const struct checkpoint_value *value
 *   The value.
 * @param const char *line
 *   The line, and everything behind it.
 * @param struct checkpoint_error *error
 *   Receives the difference. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when they are the same; otherwise CHECKPOINT_OTHER_RUN.
 */
static enum checkpoint_status compare_value(const struct checkpoint_value *value, const char *line, struct checkpoint_error *error) {
  const char *text = find_value_text(value, line);
  if (text == NULL) {
    return refuse_missing_value(value, error);
  }
  size_t length = strcspn(text, "\n");
  if (!str_is_same_text(text, length, value->text)) {
    return refuse_other_text(value, text, length, error);
  }
  return CHECKPOINT_OK;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_compare_values(const struct checkpoint_run *run, const char *text, const char **part_lines_out, struct checkpoint_error *error) {
  const char *line = text;
  for (size_t i = 0; i < run->value_count; i++) {
    enum checkpoint_status status = compare_value(&run->values[i], line, error);
    if (status != CHECKPOINT_OK) {
      return status;
    }

    // It was the same, so it has its line end.
    size_t length = strcspn(line, "\n");
    line = &line[length + 1];
  }
  *part_lines_out = line;
  return CHECKPOINT_OK;
}
