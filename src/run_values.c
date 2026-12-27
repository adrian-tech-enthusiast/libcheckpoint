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
 * Tell why a value can't stand in the file.
 *
 * @param const struct checkpoint_value *value
 *   The value.
 *
 * @return const char*
 *   The reason; NULL when the value is right.
 */
static const char* check_value(const struct checkpoint_value *value) {
  if (value->name == NULL || value->text == NULL) {
    return "a value of the run has no name or no text.";
  }
  // The line of a part begins with a digit.
  int begins_with_digit = value->name[0] >= '0' && value->name[0] <= '9';
  if (value->name[0] == '\0' || begins_with_digit != 0) {
    return "the name of a value is empty or begins with a digit.";
  }
  if (strpbrk(value->name, ":\n") != NULL || strchr(value->text, '\n') != NULL) {
    return "a value has a line break, or a colon in its name.";
  }
  return NULL;
}

/**
 * Tell why the values of a run can't stand in the file.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return const char*
 *   The first reason; NULL when each value is right.
 */
static const char* check_values(const struct checkpoint_run *run) {
  for (size_t i = 0; i < run->value_count; i++) {
    const char *reason = check_value(&run->values[i]);
    if (reason != NULL) {
      return reason;
    }
  }
  return NULL;
}

/** {@inheritdoc} */
const char* checkpoint_internal_check_run(const struct checkpoint_run *run) {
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
  size_t name_length = strlen(value->name);
  if (strncmp(line, value->name, name_length) != 0) {
    return NULL;
  }
  const char *separator = &line[name_length];
  size_t separator_length = strlen(CHECKPOINT_SEPARATOR);
  if (strncmp(separator, CHECKPOINT_SEPARATOR, separator_length) != 0) {
    return NULL;
  }
  return &separator[separator_length];
}

/**
 * Copy what a message shows of a text. A text that is too long loses its end, and no letter is
 * cut in the middle.
 *
 * @param char *shown_text
 *   Receives the copy.
 * @param size_t size
 *   The room for it, with the closing NUL.
 * @param const char *text
 *   The text. It may go on behind its length.
 * @param size_t length
 *   Its length.
 */
static void copy_shown_text(char *shown_text, size_t size, const char *text, size_t length) {
  size_t room = (length < size) ? length : size - 1;
  size_t shown_length = st_text_start(text, room);
  memcpy(shown_text, text, shown_length);
  shown_text[shown_length] = '\0';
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
  size_t name_length = strlen(value->name);
  size_t run_length = strlen(value->text);
  copy_shown_text(name, sizeof(name), value->name, name_length);
  copy_shown_text(file_text, sizeof(file_text), text, length);
  copy_shown_text(run_text, sizeof(run_text), value->text, run_length);
  char difference[CHECKPOINT_MESSAGE_SIZE];
  // The room is enough for a name and two texts of the greatest length.
  (void)snprintf(difference, sizeof(difference), "is from another run: its '%s' is '%s', and not '%s'.", name, file_text, run_text);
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
  size_t name_length = strlen(value->name);
  copy_shown_text(name, sizeof(name), value->name, name_length);
  char difference[CHECKPOINT_MESSAGE_SIZE];
  // The room is enough for a name of the greatest length.
  (void)snprintf(difference, sizeof(difference), "is from another run: it has no value '%s' at this place.", name);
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
  if (length != strlen(value->text) || strncmp(text, value->text, length) != 0) {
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
