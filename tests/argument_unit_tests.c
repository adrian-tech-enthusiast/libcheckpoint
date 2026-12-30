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

#include <stdint.h>
#include <stdlib.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "argument_unit_tests.h"
#include "kept_messages.h"
#include "test_files.h"
#include "test_run.h"

/**
 * The reasons that more than one case has.
 */
#define NO_RUN "there is no run, or it has no path."
#define NO_VALUE "the run has no value that tells it from another one."

/**
 * Give a run to each function that opens a file. All refuse it, and the file that is there
 * stays.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *reason
 *   The reason.
 * @param const char *name
 *   What is wrong with the run, for the line that is printed.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_refused_run(const struct checkpoint_run *run, const char *reason, const char *name) {
  const char *const reasons[] = {reason, reason, reason};
  int wrong_count = test_files_write(WIDE_LINES THREE_PARTS);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_create(run) != NULL);
  wrong_count += (checkpoint_overwrite(run) != NULL);
  wrong_count += (checkpoint_resume(run, test_run_take_any, NULL) != NULL);
  wrong_count += !kept_messages_are_reasons(reasons, 3);
  return test_files_report("three functions", wrong_count, WIDE_LINES THREE_PARTS, name);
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
   * The reason.
   *
   * @var const char *reason.
   */
  const char *reason;
};

/**
 * Check the runs with a wrong path or number, or without values.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_refused_runs(void) {
  const struct checkpoint_value *values = wide_run.values;

  // The name of the check. The path, the values, their number, the parts, and the most cells.
  const struct refused_run cases[] = {
    {"no path", {NULL, values, 2, 5, 2}, NO_RUN},
    {"no values", {TEST_PATH, NULL, 2, 5, 2}, NO_VALUE},
    {"a number of 0 values", {TEST_PATH, values, 0, 5, 2}, NO_VALUE},
    {"a number of 0 parts", {TEST_PATH, values, 2, 0, 2}, "the run has no parts."},
    {"more cells than a size_t counts", {TEST_PATH, values, 2, 5, SIZE_MAX}, "a part has more cells than fit into the memory."},
    {"cells that need all the memory", {TEST_PATH, values, 2, 5, SIZE_MAX - 1}, "the memory is missing."},
  };
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    failure_count += check_refused_run(&cases[i].run, cases[i].reason, cases[i].name);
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
   * The reason.
   *
   * @var const char *reason.
   */
  const char *reason;
};

/**
 * Check the runs with a value that can't stand in a file.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_refused_values(void) {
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
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    struct checkpoint_run run = wide_run;
    run.values = cases[i].values;
    run.value_count = cases[i].count;
    failure_count += check_refused_run(&run, cases[i].reason, cases[i].name);
  }
  return failure_count;
}

/**
 * Call each function without the run or the file that it needs.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_missing_objects(void) {
  static const char *const reasons[] = {
    NO_RUN, NO_RUN, NO_RUN, "checkpoint_add() needs an open file.", "checkpoint_has_part() needs an open file.", "checkpoint_finish() needs an open file.",
  };
  int wrong_count = kept_messages_start();
  wrong_count += (checkpoint_create(NULL) != NULL);
  wrong_count += (checkpoint_overwrite(NULL) != NULL);
  wrong_count += (checkpoint_resume(NULL, test_run_take_any, NULL) != NULL);
  wrong_count += (checkpoint_add(NULL, 0, NULL, 0) != CHECKPOINT_PART_REFUSED);
  wrong_count += checkpoint_has_part(NULL, 0);
  wrong_count += (checkpoint_finish(NULL) != 1);
  wrong_count += checkpoint_close(NULL); // It says nothing: there is nothing to close.
  wrong_count += !kept_messages_are_reasons(reasons, sizeof(reasons) / sizeof(reasons[0]));
  return unit_test_report("every function", wrong_count == 0, "no run and no open file");
}

/**
 * Call the functions that need something else without it.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_missing_pointers(void) {
  static const char no_place[] = "checkpoint_count() needs a path and a place for its answer.";
  static const char *const reasons[] = {"checkpoint_resume() needs a function that takes the parts.", no_place, no_place};
  size_t count = 99;
  int wrong_count = test_files_write(WIDE_LINES THREE_PARTS);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_resume(&wide_run, NULL, NULL) != NULL);
  wrong_count += checkpoint_count(NULL, &count) != CHECKPOINT_FAILURE || count != 0;
  wrong_count += (checkpoint_count(TEST_PATH, NULL) != CHECKPOINT_FAILURE);
  wrong_count += !kept_messages_are_reasons(reasons, sizeof(reasons) / sizeof(reasons[0]));
  return test_files_report("two functions", wrong_count, WIDE_LINES THREE_PARTS, "no path, no place for the answer, and no function for the parts");
}

/** {@inheritdoc} */
int run_argument_unit_tests(void) {
  int failure_count = check_refused_runs();
  failure_count += check_refused_values();
  failure_count += check_missing_objects();
  failure_count += check_missing_pointers();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
