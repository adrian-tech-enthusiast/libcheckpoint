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
 * @file error_unit_tests.c
 * @brief Tests the sentences of the statuses and of the errors. The other tests compare the
 *   sentence of each refusal with its parts.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <test.h>
#include "../include/checkpoint_status_codes.h"
#include "error_unit_tests.h"
#include "test_errors.h"

/**
 * A path for the sentences.
 */
#define RUN_PATH "runs/long.txt"

/**
 * A status and its sentence.
 */
struct status_sentence {

  /**
   * What is checked, for the line that is printed.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The status.
   *
   * @var enum checkpoint_status status.
   */
  enum checkpoint_status status;

  /**
   * Its sentence.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * Every status, and two numbers that are none.
 */
static const struct status_sentence sentences[] = {
  {"the sentence of CHECKPOINT_OK", CHECKPOINT_OK, "It worked."},
  {"the sentence of CHECKPOINT_BAD_ARGUMENT", CHECKPOINT_BAD_ARGUMENT, "The call is wrong: an argument is missing, or has a value that is not allowed."},
  {"the sentence of CHECKPOINT_NO_MEMORY", CHECKPOINT_NO_MEMORY, "There is not enough memory."},
  {"the sentence of CHECKPOINT_WRONG_FORM", CHECKPOINT_WRONG_FORM, "The file is not the file of a run."},
  {"the sentence of CHECKPOINT_READ_FAILED", CHECKPOINT_READ_FAILED, "The system could not open or read the file."},
  {"the sentence of CHECKPOINT_WRITE_FAILED", CHECKPOINT_WRITE_FAILED, "The system could not write or delete the file."},
  {"the sentence of CHECKPOINT_CALLBACK_FAILED", CHECKPOINT_CALLBACK_FAILED, "The function that takes the parts refused one."},
  {"the sentence of CHECKPOINT_MISSING", CHECKPOINT_MISSING, "There is no file to go on with."},
  {"the sentence of CHECKPOINT_ALREADY_THERE", CHECKPOINT_ALREADY_THERE, "There is a file already."},
  {"the sentence of CHECKPOINT_IN_USE", CHECKPOINT_IN_USE, "This program or another one has the file open."},
  {"the sentence of CHECKPOINT_NO_LOCKS", CHECKPOINT_NO_LOCKS, "The drive gives no locks, and the run needs one."},
  {"the sentence of CHECKPOINT_OTHER_RUN", CHECKPOINT_OTHER_RUN, "The file is from a run with other values."},
  {"the sentence of CHECKPOINT_REPLACED", CHECKPOINT_REPLACED, "The path does not lead to the file of this run any more."},
  {"the sentence of CHECKPOINT_INCOMPLETE", CHECKPOINT_INCOMPLETE, "The run is not complete: parts are missing."},
  {"the sentence of CHECKPOINT_NO_ROOM", CHECKPOINT_NO_ROOM, "The array has no room for every missing part."},
  {"the sentence of CHECKPOINT_NOT_FINITE", CHECKPOINT_NOT_FINITE, "A number of a part is NaN or infinite."},
  {"the sentence of the number behind the last status", (enum checkpoint_status)(CHECKPOINT_NOT_FINITE + 1), "This number is no status of libcheckpoint."},
  {"the sentence of a number below the first status", (enum checkpoint_status)-1, "This number is no status of libcheckpoint."},
};

/**
 * An error and its sentence.
 */
struct error_sentence {

  /**
   * What is checked, for the line that is printed.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The error.
   *
   * @var struct checkpoint_error error.
   */
  struct checkpoint_error error;

  /**
   * The path that the sentence gets. It may be NULL.
   *
   * @var const char *path.
   */
  const char *path;

  /**
   * The sentence.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * Errors that a program can have put together itself, or that it gives on without a path.
 */
static const struct error_sentence errors[] = {
  {"an error without a refusal", {CHECKPOINT_OK, CHECKPOINT_STEP_READ, 4, 5, "left over"}, RUN_PATH, ""},
  {"a reason without a step", {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "the run has no parts"}, RUN_PATH, "the run has no parts."},
  {"a reason about the file", {CHECKPOINT_ALREADY_THERE, CHECKPOINT_STEP_CHECK, 0, 0, "is there already"}, RUN_PATH, "'" RUN_PATH "' is there already."},
  {"a reason about the file, without its path", {CHECKPOINT_ALREADY_THERE, CHECKPOINT_STEP_CHECK, 0, 0, "is there already"}, NULL, "the file is there already."},
  {"a path with control characters", {CHECKPOINT_IN_USE, CHECKPOINT_STEP_CHECK, 0, 0, "is in use by this program or another one"}, "a\nb\x1B[2J\xC2\x9B.txt", "'a b [2J .txt' is in use by this program or another one."},
  {"the largest line", {CHECKPOINT_WRONG_FORM, CHECKPOINT_STEP_GO_ON, SIZE_MAX, 0, "has a part for the second time"}, RUN_PATH, "cannot go on with '" RUN_PATH "': its line 18446744073709551615 has a part for the second time."},
  {"a step behind the last one", {CHECKPOINT_READ_FAILED, (enum checkpoint_step)(CHECKPOINT_STEP_DELETE + 1), 0, 5, "Input/output error"}, RUN_PATH, "Input/output error."},
  {"a step below the first one", {CHECKPOINT_READ_FAILED, (enum checkpoint_step)-1, 0, 5, "Input/output error"}, RUN_PATH, "Input/output error."},
};

/**
 * Write a sentence into the memory of its path.
 *
 * @param size_t path_start
 *   Where the path begins in the block.
 * @param size_t text_start
 *   Where the sentence begins in it.
 * @param const char *name
 *   What the test is for.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_shared_path(size_t path_start, size_t text_start, const char *name) {
  const struct checkpoint_error error = {CHECKPOINT_WRONG_FORM, CHECKPOINT_STEP_GO_ON, 5, 0, "has a part for the second time"};
  char block[CHECKPOINT_ERROR_TEXT_SIZE + sizeof(RUN_PATH)];
  memset(block, 'x', sizeof(block));
  memcpy(&block[path_start], RUN_PATH, sizeof(RUN_PATH));
  checkpoint_error_text(&error, &block[path_start], &block[text_start]);
  return unit_test_text(name, &block[text_start], "cannot go on with '" RUN_PATH "': its line 5 has a part for the second time.");
}

/** {@inheritdoc} */
size_t run_error_unit_tests(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(sentences) / sizeof(sentences[0]); i++) {
    const char *text = checkpoint_status_text(sentences[i].status);
    failure_count += unit_test_text(sentences[i].name, text, sentences[i].text);
  }
  for (size_t i = 0; i < sizeof(errors) / sizeof(errors[0]); i++) {
    const struct expected_error expected = {errors[i].error.status, errors[i].error.step, errors[i].error.line, errors[i].error.system_error, errors[i].text};
    bool is_right = test_errors_has(&errors[i].error, errors[i].path, &expected);
    failure_count += unit_test_report("checkpoint_error_text()", errors[i].name, is_right);
  }
  failure_count += check_shared_path(0, 0, "a sentence in the place of its path");
  failure_count += check_shared_path(0, 4, "a sentence that begins inside of its path");
  failure_count += check_shared_path(4, 0, "a sentence that begins before its path");
  char text[CHECKPOINT_ERROR_TEXT_SIZE];
  memset(text, 0xFF, sizeof(text));
  checkpoint_error_text(NULL, RUN_PATH, text);
  return failure_count + unit_test_text("the sentence of no error at all", text, "");
}
