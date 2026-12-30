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
 * @brief Tests what the messages show of a long path.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "kept_messages.h"
#include "long_path_unit_tests.h"
#include "test_files.h"
#include "test_run.h"

/**
 * How often "./" stands in front of the name of the run's file. The path still leads to it.
 */
#define FOLDER_COUNT 300

/**
 * The most bytes of a path that a message shows: its last ones.
 */
#define SHOWN_LENGTH 450

/**
 * The room for a message.
 */
#define MESSAGE_SIZE 1024

/**
 * The path of the tests.
 */
static char long_path[2 * FOLDER_COUNT + sizeof(TEST_PATH)];

/**
 * Do something with the wide run at the long path that fails.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return int
 *   How many things were wrong.
 */
typedef int (*fail_function)(const struct checkpoint_run *run);

/**
 * Go on with a file that is refused: a fail_function.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return int
 *   How many things were wrong.
 */
static int fail_to_resume(const struct checkpoint_run *run) {
  return checkpoint_resume(run, test_run_take_any, NULL) != NULL;
}

/**
 * Start a run where there is a file: a fail_function.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return int
 *   How many things were wrong.
 */
static int fail_to_create(const struct checkpoint_run *run) {
  return checkpoint_create(run) != NULL;
}

/**
 * Finish a run that misses two of its five parts: a fail_function.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return int
 *   How many things were wrong.
 */
static int fail_to_finish(const struct checkpoint_run *run) {
  struct checkpoint *checkpoint = checkpoint_resume(run, test_run_take_any, NULL);
  int wrong_count = (checkpoint == NULL);
  return wrong_count + (checkpoint_finish(checkpoint) != 1);
}

/**
 * A message about the file at the long path.
 */
struct path_message {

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
   * What the message has in front of the path.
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
 * Check a message: it shows the end of the path, with the name of the file.
 *
 * @param const struct path_message *message
 *   The message.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_message(const struct path_message *message) {
  struct checkpoint_run run = wide_run;
  run.path = long_path;
  size_t length = strlen(long_path);
  const char *shown_path = &long_path[length - SHOWN_LENGTH];
  char expected[MESSAGE_SIZE];
  (void)snprintf(expected, sizeof(expected), MESSAGE_START "%s'%s'%s.\n", message->before, shown_path, message->behind);
  int wrong_count = test_files_write(message->text);
  wrong_count += kept_messages_start();
  wrong_count += message->fail(&run);
  wrong_count += !kept_messages_are(expected);
  return test_files_report("a long path", wrong_count, message->text, message->name);
}

/** {@inheritdoc} */
int run_long_path_unit_tests(void) {
  static const struct path_message messages[] = {
    {"a value of another run", "seed: 8\n", fail_to_resume, "", " is from another run: its 'seed' is '8', and not '7'"},
    {"a wrong line", WIDE_LINES "x\n", fail_to_resume, "cannot go on with ", ": its line 3 doesn't begin with the number of a part"},
    {"a file that is there", WIDE_LINES, fail_to_create, "", " is there already. checkpoint_resume() goes on with it, and checkpoint_overwrite() replaces it"},
    {"parts that are missing", WIDE_LINES THREE_PARTS, fail_to_finish, "cannot finish ", " with 2 of its 5 parts missing"},
  };
  for (size_t i = 0; i < FOLDER_COUNT; i++) {
    memcpy(&long_path[2 * i], "./", 2);
  }
  memcpy(&long_path[2 * FOLDER_COUNT], TEST_PATH, sizeof(TEST_PATH));
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(messages) / sizeof(messages[0]); i++) {
    failure_count += check_message(&messages[i]);
  }
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
