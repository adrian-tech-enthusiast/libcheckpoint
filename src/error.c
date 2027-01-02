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
 * @file error.c
 * @brief The error of a call: what was refused, and the sentence about it.
 */

#include <file_status_codes.h>
#include <str_copy.h>
#include <str_rule_exceptions.h>
#include <utf8.h>
#include "error.h"

/**
 * The most bytes that a sentence shows of a path. A longer one loses its beginning.
 */
#define PATH_LENGTH 450

/**
 * The room for a path in quotes, or for what stands in its place.
 */
#define PLACE_SIZE (PATH_LENGTH + sizeof("''"))

/**
 * The room for the number of a line, with the words around it. The number has at most 20 digits.
 */
#define LINE_SIZE 32

/**
 * More than all words of the library in a sentence.
 */
#define WORDS_SIZE 64

_Static_assert(WORDS_SIZE + PLACE_SIZE + LINE_SIZE + CHECKPOINT_REASON_SIZE <= CHECKPOINT_ERROR_TEXT_SIZE, "libcheckpoint needs room for each sentence");

/**
 * What a sentence has around the path.
 */
struct step_words {

  /**
   * The words in front of it, with a space at their end.
   *
   * @var const char *before.
   */
  const char *before;

  /**
   * What stands between it and the reason, or the line.
   *
   * @var const char *behind.
   */
  const char *behind;
};

/**
 * The words for each step that has a path.
 */
static const struct step_words words_of_steps[] = {
  [CHECKPOINT_STEP_CHECK] = {"", " "},
  [CHECKPOINT_STEP_START] = {"cannot start the '.unfinished' file of ", ": "},
  [CHECKPOINT_STEP_OPEN] = {"cannot open ", ": "},
  [CHECKPOINT_STEP_READ] = {"cannot read ", ": "},
  [CHECKPOINT_STEP_GO_ON] = {"cannot go on with ", ": "},
  [CHECKPOINT_STEP_WRITE] = {"cannot write ", ": "},
  [CHECKPOINT_STEP_FIND] = {"cannot find ", ": "},
  [CHECKPOINT_STEP_FINISH] = {"cannot finish ", " "},
  [CHECKPOINT_STEP_DELETE] = {"cannot delete ", ": "},
};

/** {@inheritdoc} */
void checkpoint_internal_clear_error(struct checkpoint_error *error) {
  if (error == NULL) {
    return;
  }
  error->status = CHECKPOINT_OK;
  error->step = CHECKPOINT_STEP_NONE;
  error->line = 0;
  error->system_error = 0;
  error->reason[0] = '\0';
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_refuse(struct checkpoint_error *error, enum checkpoint_status status, enum checkpoint_step step, const char *reason) {
  if (error == NULL) {
    return status;
  }
  error->status = status;
  error->step = step;
  error->line = 0;
  error->system_error = 0;
  str_copy_text_into(reason, error->reason, sizeof(error->reason));

  // A reason can show what a damaged file holds, and a terminal would obey a control character.
  utf8_replace_controls(error->reason);
  return status;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_refuse_memory(struct checkpoint_error *error) {
  return checkpoint_internal_refuse(error, CHECKPOINT_NO_MEMORY, CHECKPOINT_STEP_NONE, "there is not enough memory");
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_refuse_line(struct checkpoint_error *error, enum checkpoint_status status, size_t line, const char *reason) {
  enum checkpoint_status refusal = checkpoint_internal_refuse(error, status, CHECKPOINT_STEP_GO_ON, reason);
  if (error != NULL) {
    error->line = line;
  }
  return refusal;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_refuse_system(struct checkpoint_error *error, enum checkpoint_status status, enum checkpoint_step step, enum file_status file_status, int system_error) {
  if (file_status == FILE_NO_MEMORY) {
    return checkpoint_internal_refuse_memory(error);
  }
  char reason[CHECKPOINT_REASON_SIZE];

  // It gets no path, because the sentence has it in front of the reason already.
  file_error_text(file_status, system_error, NULL, reason, sizeof(reason));
  enum checkpoint_status refusal = checkpoint_internal_refuse(error, status, step, reason);
  if (error != NULL) {
    error->system_error = system_error;
  }
  return refusal;
}

/**
 * Write a path in quotes, or the words that stand in its place.
 *
 * @param const char *path
 *   The path, or NULL.
 * @param char *place_out
 *   Receives the text. It has PLACE_SIZE bytes.
 */
static void write_place(const char *path, char *place_out) {
  if (path == NULL) {
    str_copy_text_into("the file", place_out, PLACE_SIZE);
    return;
  }
  const char *shown_path = utf8_find_end(path, PATH_LENGTH);
  str_format_text(place_out, PLACE_SIZE, "'%s'", shown_path);
  utf8_replace_controls(place_out);
}

/** {@inheritdoc} */
void checkpoint_error_text(const struct checkpoint_error *error, const char *path, char text_out[static CHECKPOINT_ERROR_TEXT_SIZE]) {
  if (error == NULL || error->status == CHECKPOINT_OK) {
    text_out[0] = '\0';
    return;
  }
  size_t step = (size_t)error->step;
  if (step == CHECKPOINT_STEP_NONE || step >= sizeof(words_of_steps) / sizeof(words_of_steps[0])) {
    str_format_text(text_out, CHECKPOINT_ERROR_TEXT_SIZE, "%s.", error->reason);
    return;
  }

  // The path may stand in the memory of the sentence, so it is read before anything is written.
  char place[PLACE_SIZE];
  write_place(path, place);
  char line[LINE_SIZE] = "";
  if (error->line > 0) {
    str_format_text(line, sizeof(line), "its line %zu ", error->line);
  }
  const struct step_words *words = &words_of_steps[step];
  str_format_text(text_out, CHECKPOINT_ERROR_TEXT_SIZE, "%s%s%s%s%s.", words->before, place, words->behind, line, error->reason);
}
