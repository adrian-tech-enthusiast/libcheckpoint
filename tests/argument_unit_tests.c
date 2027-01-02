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
 * @file argument_unit_tests.c
 * @brief Tests the runs and the arguments that no function takes.
 */

#include <stddef.h>
#include <stdint.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "argument_unit_tests.h"
#include "checked_files.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * The sentences that more than one case has.
 */
#define NO_RUN "there is no run, or it has no path."
#define NO_VALUE "the run has no value that tells it from another one."
#define NO_LOCK "the run doesn't say whether it needs a lock."

/**
 * Give a run to each function that opens a file. All refuse it, and the file that is there
 * stays.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const struct expected_error *expected
 *   The refusal.
 * @param const char *name
 *   What is wrong with the run, for the line that is printed.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refused_run(const struct checkpoint_run *run, const struct expected_error *expected, const char *name) {
  size_t wrong_count = checked_files_write(WIDE_LINES THREE_PARTS);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_create(run, &error) != NULL);
  wrong_count += !test_errors_has(&error, NULL, expected);
  error = test_errors_spoil();
  wrong_count += (checkpoint_overwrite(run, &error) != NULL);
  wrong_count += !test_errors_has(&error, NULL, expected);
  error = test_errors_spoil();
  wrong_count += (checkpoint_resume(run, test_run_take_any, NULL, &error) != NULL);
  wrong_count += !test_errors_has(&error, NULL, expected);
  error = test_errors_spoil();
  wrong_count += (checkpoint_open(run, test_run_take_any, NULL, &error) != NULL);
  wrong_count += !test_errors_has(&error, NULL, expected);

  // Whoever asks for no reason gets the same answer.
  wrong_count += (checkpoint_create(run, NULL) != NULL);
  return checked_files_report("four functions", wrong_count, WIDE_LINES THREE_PARTS, name);
}

/**
 * A run that is refused.
 */
struct refused_run {

  /**
   * What is wrong with it, for the line that is printed.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The run.
   *
   * @var struct checkpoint_run run.
   */
  struct checkpoint_run run;

  /**
   * The kind of the refusal.
   *
   * @var enum checkpoint_status status.
   */
  enum checkpoint_status status;

  /**
   * The sentence.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * Check the runs with a wrong path or number, or without values.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refused_runs(void) {
  const struct checkpoint_value *values = wide_run.values;

  // The name of the check. The path, the values, their number, the parts, the most cells, and the
  // lock.
  const struct refused_run cases[] = {
    {"no path", {NULL, values, 2, 5, 2, CHECKPOINT_LOCK_NEEDED}, CHECKPOINT_BAD_ARGUMENT, NO_RUN},
    {"no values", {TEST_PATH, NULL, 2, 5, 2, CHECKPOINT_LOCK_NEEDED}, CHECKPOINT_BAD_ARGUMENT, NO_VALUE},
    {"a number of 0 values", {TEST_PATH, values, 0, 5, 2, CHECKPOINT_LOCK_NEEDED}, CHECKPOINT_BAD_ARGUMENT, NO_VALUE},
    {"a number of 0 parts", {TEST_PATH, values, 2, 0, 2, CHECKPOINT_LOCK_NEEDED}, CHECKPOINT_BAD_ARGUMENT, "the run has no parts."},
    {"more cells than a size_t counts", {TEST_PATH, values, 2, 5, SIZE_MAX, CHECKPOINT_LOCK_NEEDED}, CHECKPOINT_BAD_ARGUMENT, "a part has more cells than fit into the memory."},
    {"cells that need all the memory", {TEST_PATH, values, 2, 5, SIZE_MAX - 1, CHECKPOINT_LOCK_NEEDED}, CHECKPOINT_NO_MEMORY, "there is not enough memory."},
    {"a lock that nobody has decided", {.path = TEST_PATH, .values = values, .value_count = 2, .part_count = 5, .max_cell_count = 2}, CHECKPOINT_BAD_ARGUMENT, NO_LOCK},
    {"a lock above the enum", {TEST_PATH, values, 2, 5, 2, (enum checkpoint_lock)3}, CHECKPOINT_BAD_ARGUMENT, NO_LOCK},
  };
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    const struct expected_error expected = {cases[i].status, CHECKPOINT_STEP_NONE, 0, 0, cases[i].text};
    failure_count += check_refused_run(&cases[i].run, &expected, cases[i].name);
  }
  return failure_count;
}

/**
 * The values of a run that is refused.
 */
struct refused_values {

  /**
   * What is wrong with it, for the line that is printed.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * One or two values.
   *
   * @var struct checkpoint_value values[2].
   */
  struct checkpoint_value values[2];

  /**
   * How many there are.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * The sentence.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * Check the runs with a value that can't stand in a file.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refused_values(void) {
  static const struct refused_values cases[] = {
    {"a value without a name", {{NULL, "7"}}, 1, "value 1 of the run has no name."},
    {"a value without a text", {{"seed", NULL}}, 1, "value 1 of the run has no text."},
    {"a second value without a text", {{"seed", "7"}, {"input", NULL}}, 2, "value 2 of the run has no text."},
    {"an empty name", {{"", "7"}}, 1, "value 1 of the run has an empty name."},
    {"a name that begins with 0", {{"0a", "7"}}, 1, "value 1 of the run has a name that begins with a digit."},
    {"a name that begins with 9", {{"9a", "7"}}, 1, "value 1 of the run has a name that begins with a digit."},
    {"a colon in a name", {{"a:b", "7"}}, 1, "value 1 of the run has a colon in its name."},
    {"a line break in a name", {{"a\nb", "7"}}, 1, "value 1 of the run has a line break in its name."},
    {"a line break in a text", {{"seed", "7\n8"}}, 1, "value 1 of the run has a line break in its text."},
  };
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    struct checkpoint_run run = wide_run;
    run.values = cases[i].values;
    run.value_count = cases[i].count;
    const struct expected_error expected = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, cases[i].text};
    failure_count += check_refused_run(&run, &expected, cases[i].name);
  }
  return failure_count;
}

/**
 * Begin a run that isn't there, in each of the three ways.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_missing_run(void) {
  static const struct expected_error no_run = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, NO_RUN};
  return check_refused_run(NULL, &no_run, "no run at all");
}

/**
 * Call each function that needs an open file without one: with NULL, and with the address of a
 * pointer that is NULL.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_missing_file(void) {
  static const struct expected_error no_file_to_add = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "checkpoint_add() needs an open file."};
  static const struct expected_error no_file_to_finish = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "checkpoint_finish() needs an open file."};
  struct checkpoint *missing_file = NULL;
  struct checkpoint **const places[] = {NULL, &missing_file};
  struct checkpoint_error error = test_errors_spoil();
  size_t wrong_count = (checkpoint_add(NULL, 0, NULL, 0, &error) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += !test_errors_has(&error, NULL, &no_file_to_add);
  wrong_count += (checkpoint_add(NULL, 0, NULL, 0, NULL) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += checkpoint_has_part(NULL, 0);
  for (size_t i = 0; i < sizeof(places) / sizeof(places[0]); i++) {
    error = test_errors_spoil();
    wrong_count += (checkpoint_finish(places[i], &error) != CHECKPOINT_BAD_ARGUMENT);
    wrong_count += !test_errors_has(&error, NULL, &no_file_to_finish);
    wrong_count += (checkpoint_finish(places[i], NULL) != CHECKPOINT_BAD_ARGUMENT);

    // There is nothing to close, so nothing is wrong.
    error = test_errors_spoil();
    wrong_count += (checkpoint_close(places[i], &error) != CHECKPOINT_OK);
    wrong_count += !test_errors_is_clear(&error);
    wrong_count += (checkpoint_close(places[i], NULL) != CHECKPOINT_OK);
  }
  return unit_test_report("four functions", "no open file", wrong_count == 0);
}

/**
 * Call the functions that need something else without it.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_missing_pointers(void) {
  static const struct expected_error no_function = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "there is no function that takes the parts."};
  static const struct expected_error no_place = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "checkpoint_count() needs a path and a place for its answer."};
  size_t count = 99;
  size_t wrong_count = checked_files_write(WIDE_LINES THREE_PARTS);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_resume(&wide_run, NULL, NULL, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_function);
  error = test_errors_spoil();
  wrong_count += (checkpoint_open(&wide_run, NULL, NULL, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_function);
  error = test_errors_spoil();
  wrong_count += checkpoint_count(NULL, &count, &error) != CHECKPOINT_COUNT_FAILED || count != SIZE_MAX;
  wrong_count += !test_errors_has(&error, NULL, &no_place);
  error = test_errors_spoil();
  wrong_count += (checkpoint_count(TEST_PATH, NULL, &error) != CHECKPOINT_COUNT_FAILED);
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_place);
  wrong_count += (checkpoint_count(TEST_PATH, NULL, NULL) != CHECKPOINT_COUNT_FAILED);
  return checked_files_report("three functions", wrong_count, WIDE_LINES THREE_PARTS, "no path, no place for the answer, and no function for the parts");
}

/** {@inheritdoc} */
size_t run_argument_unit_tests(void) {
  size_t failure_count = check_refused_runs();
  failure_count += check_refused_values();
  failure_count += check_missing_run();
  failure_count += check_missing_file();
  failure_count += check_missing_pointers();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
