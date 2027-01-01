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
 * @file long_path_unit_tests.c
 * @brief Tests what the sentences show of a long path.
 */

#include <stdio.h>
#include <string.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "long_path_unit_tests.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * How often "./" stands in front of the name of the run's file. The path still leads to it.
 */
#define FOLDER_COUNT 300

/**
 * The most bytes of a path that a sentence shows: its last ones.
 */
#define SHOWN_LENGTH 450

/**
 * The path of the tests.
 */
static char long_path[2 * FOLDER_COUNT + sizeof(TEST_PATH)];

/**
 * Do something with the wide run at the long path that fails.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param struct checkpoint_error *error
 *   Receives the parts of the refusal.
 *
 * @return size_t
 *   How many things were wrong.
 */
typedef size_t (*fail_function)(const struct checkpoint_run *run, struct checkpoint_error *error);

/**
 * Go on with a file that is refused: a fail_function.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param struct checkpoint_error *error
 *   Receives the parts of the refusal.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t fail_to_resume(const struct checkpoint_run *run, struct checkpoint_error *error) {
  return checkpoint_resume(run, test_run_take_any, NULL, error) != NULL;
}

/**
 * Start a run where there is a file: a fail_function.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param struct checkpoint_error *error
 *   Receives the parts of the refusal.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t fail_to_create(const struct checkpoint_run *run, struct checkpoint_error *error) {
  return checkpoint_create(run, error) != NULL;
}

/**
 * Finish a run that misses two of its five parts: a fail_function.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param struct checkpoint_error *error
 *   Receives the parts of the refusal.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t fail_to_finish(const struct checkpoint_run *run, struct checkpoint_error *error) {
  struct checkpoint *checkpoint = checkpoint_resume(run, test_run_take_any, NULL, error);
  size_t wrong_count = (checkpoint == NULL);
  return wrong_count + (checkpoint_finish(&checkpoint, error) != CHECKPOINT_INCOMPLETE);
}

/**
 * A sentence about the file at the long path.
 */
struct path_sentence {

  /**
   * Which one it is, for the line that is printed.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * What the file holds.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * What fails.
   *
   * @var fail_function fail.
   */
  fail_function fail;

  /**
   * The kind, the step and the line of the error.
   *
   * @var struct expected_error error.
   */
  struct expected_error error;

  /**
   * What the sentence has in front of the path.
   *
   * @var const char *before.
   */
  const char *before;

  /**
   * What it has behind the path.
   *
   * @var const char *behind.
   */
  const char *behind;
};

/**
 * Check a sentence: it shows the end of the path, with the name of the file.
 *
 * @param const struct path_sentence *sentence
 *   The sentence.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_sentence(const struct path_sentence *sentence) {
  struct checkpoint_run run = wide_run;
  run.path = long_path;
  size_t length = strlen(long_path);
  const char *shown_path = &long_path[length - SHOWN_LENGTH];
  char text[CHECKPOINT_ERROR_TEXT_SIZE];
  (void)snprintf(text, sizeof(text), "%s'%s'%s.", sentence->before, shown_path, sentence->behind);
  struct expected_error expected = sentence->error;
  expected.text = text;
  struct checkpoint_error error = test_errors_spoil();
  size_t wrong_count = checked_files_write(sentence->text);
  wrong_count += sentence->fail(&run, &error);
  wrong_count += !test_errors_has(&error, long_path, &expected);
  return checked_files_report("a long path", wrong_count, sentence->text, sentence->name);
}

/**
 * Check the longest sentence that can be: a long path, and a file of another run whose name and
 * texts are all longer than a sentence shows. It is whole, with its point.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_longest_sentence(void) {
  char name[101];
  char run_text[301];
  char file_text[301];
  memset(name, 'n', sizeof(name) - 1);
  memset(run_text, 'r', sizeof(run_text) - 1);
  memset(file_text, 'f', sizeof(file_text) - 1);
  name[sizeof(name) - 1] = '\0';
  run_text[sizeof(run_text) - 1] = '\0';
  file_text[sizeof(file_text) - 1] = '\0';
  const struct checkpoint_value value = {name, run_text};
  struct checkpoint_run run = wide_run;
  run.path = long_path;
  run.values = &value;
  run.value_count = 1;
  char file[sizeof(name) + sizeof(file_text) + sizeof(": \n")];
  (void)snprintf(file, sizeof(file), "%s: %s\n", name, file_text);
  size_t length = strlen(long_path);
  char text[CHECKPOINT_ERROR_TEXT_SIZE];
  (void)snprintf(text, sizeof(text), "'%s' is from another run: its '%.60s' is '%.160s', and not '%.160s'.", &long_path[length - SHOWN_LENGTH], name, file_text, run_text);
  const struct expected_error expected = {CHECKPOINT_OTHER_RUN, CHECKPOINT_STEP_CHECK, 0, 0, text};
  struct checkpoint_error error = test_errors_spoil();
  size_t wrong_count = checked_files_write(file);
  wrong_count += fail_to_resume(&run, &error);
  wrong_count += !test_errors_has(&error, long_path, &expected);
  return checked_files_report("a long path", wrong_count, file, "the longest sentence that can be");
}

/** {@inheritdoc} */
size_t run_long_path_unit_tests(void) {
  static const struct path_sentence sentences[] = {
    {"a value of another run", "seed: 8\n", fail_to_resume, {CHECKPOINT_OTHER_RUN, CHECKPOINT_STEP_CHECK, 0, 0, NULL}, "", " is from another run: its 'seed' is '8', and not '7'"},
    {"a wrong line", WIDE_LINES "x\n", fail_to_resume, {CHECKPOINT_WRONG_FORM, CHECKPOINT_STEP_GO_ON, 3, 0, NULL}, "cannot go on with ", ": its line 3 doesn't begin with the number of a part"},
    {"a file that is there", WIDE_LINES, fail_to_create, {CHECKPOINT_ALREADY_THERE, CHECKPOINT_STEP_CHECK, 0, 0, NULL}, "", " is there already. checkpoint_resume() goes on with it, and checkpoint_overwrite() replaces it"},
    {"parts that are missing", WIDE_LINES THREE_PARTS, fail_to_finish, {CHECKPOINT_INCOMPLETE, CHECKPOINT_STEP_FINISH, 0, 0, NULL}, "cannot finish ", " with 2 of its 5 parts missing"},
  };
  for (size_t i = 0; i < FOLDER_COUNT; i++) {
    memcpy(&long_path[2 * i], "./", 2);
  }
  memcpy(&long_path[2 * FOLDER_COUNT], TEST_PATH, sizeof(TEST_PATH));
  size_t failure_count = check_longest_sentence();
  for (size_t i = 0; i < sizeof(sentences) / sizeof(sentences[0]); i++) {
    failure_count += check_sentence(&sentences[i]);
  }
  checked_files_clear(); // The last test's file.
  return failure_count;
}
