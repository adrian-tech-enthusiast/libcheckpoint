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
 * @file open_unit_tests.c
 * @brief Tests the call that goes on with a run or begins one.
 */

#include <test.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "open_unit_tests.h"
#include "planned_calls.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * What checkpoint_open() is called in the lines that are printed.
 */
#define OPEN "checkpoint_open()"

/**
 * A run of another seed, and the run that another program closes meanwhile.
 */
#define OTHER_RUN_TEXT "seed: 8\n1,x\n"
#define CLOSED_RUN_TEXT SHORT_LINE "1,theirs\n"

/**
 * The cells of each new part.
 */
static const char *const test_cells[] = {"ours"};

/**
 * The run that another program has begun, for the one that closes it.
 */
static struct checkpoint *their_run;

/**
 * Keep the number of a part and how many came: a checkpoint_take_function.
 *
 * @param size_t part
 *   The part.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 * @param void *context
 *   A size_t with the number of parts that came. Only part 1 with one cell is right.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for the right one; otherwise CHECKPOINT_WRONG_FORM.
 */
static enum checkpoint_status count_part(size_t part, const char *const *cells, size_t cell_count, void *context) {
  size_t *count = context;
  (*count)++;
  return (part == 1 && cell_count == 1 && cells[0][0] != '\0') ? CHECKPOINT_OK : CHECKPOINT_WRONG_FORM;
}

/**
 * Leave the file of a run with one part, as a program does that begins it and is closed again: an
 * other_program_function.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t begin_and_close(void) {
  return checked_files_write(CLOSED_RUN_TEXT);
}

/**
 * Begin the same run, and keep it open: an other_program_function.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t begin(void) {
  their_run = checkpoint_create(&short_run, NULL);
  return their_run == NULL;
}

/**
 * Open the run, add the part 2, and close it.
 *
 * @param size_t expected_count
 *   How many parts the file has before. It is the part 1, or none.
 * @param const char *expected_text
 *   What the file has to hold at the end.
 * @param const char *name
 *   Which check it is.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_open(size_t expected_count, const char *expected_text, const char *name) {
  struct checkpoint_error error = test_errors_spoil();
  size_t count = 0;
  struct checkpoint *checkpoint = checkpoint_open(&short_run, count_part, &count, &error);
  size_t wrong_count = checkpoint == NULL || !test_errors_is_clear(&error);
  wrong_count += (count != expected_count);
  wrong_count += checkpoint_has_part(checkpoint, 0) || checkpoint_has_part(checkpoint, 1) != (expected_count == 1);
  wrong_count += (checkpoint_add(checkpoint, 2, test_cells, 1, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report(OPEN, wrong_count, expected_text, name);
}

/**
 * Begin a run where there is no file, go on with it, and go on with one that another program
 * closes just when this one has seen that there is no file.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_opened_runs(void) {
  checked_files_clear();
  size_t failure_count = check_open(0, SHORT_LINE "2,ours\n", "without a file, it begins one");
  size_t wrong_count = checked_files_write(SHORT_LINE "1,a\n");
  failure_count += check_open(1, SHORT_LINE "1,a\n2,ours\n", "it goes on with the file that is there");
  checked_files_clear();
  planned_calls_start((struct call_plan){.look_program = begin_and_close});
  failure_count += check_open(1, CLOSED_RUN_TEXT "2,ours\n", "another program begins the run and closes it meanwhile");
  struct call_report report = planned_calls_stop();
  wrong_count += (report.wrong_count != 0);
  return failure_count + unit_test_report(OPEN, "the files before its calls", wrong_count == 0);
}

/**
 * Open a run whose file is refused.
 *
 * @param const struct expected_error *expected
 *   The refusal.
 * @param const char *expected_text
 *   What the file holds before and after the call.
 * @param const char *name
 *   Which check it is.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refusal(const struct expected_error *expected, const char *expected_text, const char *name) {
  struct checkpoint_error error = test_errors_spoil();
  size_t count = 0;
  size_t wrong_count = (checkpoint_open(&short_run, count_part, &count, &error) != NULL);
  wrong_count += count != 0 || !test_errors_has(&error, TEST_PATH, expected);
  wrong_count += (checkpoint_open(&short_run, count_part, &count, NULL) != NULL);
  return checked_files_report(OPEN, wrong_count, expected_text, name);
}

/**
 * Open a run where another one has its file, where a program has the file open, and where a
 * program begins the run just when this one has seen that there is no file.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refused_files(void) {
  static const struct expected_error other_run = {CHECKPOINT_OTHER_RUN, CHECKPOINT_STEP_CHECK, 0, 0, "'" TEST_PATH "' is from another run: its 'seed' is '8', and not '7'."};
  static const struct expected_error in_use = {CHECKPOINT_IN_USE, CHECKPOINT_STEP_CHECK, 0, 0, "'" TEST_PATH "' is in use by this program or another one."};
  size_t wrong_count = checked_files_write(OTHER_RUN_TEXT);
  size_t failure_count = check_refusal(&other_run, OTHER_RUN_TEXT, "the file of another run is refused, and stays");
  struct checkpoint *checkpoint = test_run_start_short();
  failure_count += check_refusal(&in_use, SHORT_LINE, "a file that is in use is refused");
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  planned_calls_start((struct call_plan){.look_program = begin});
  failure_count += check_refusal(&in_use, SHORT_LINE, "another program begins the run meanwhile");
  struct call_report report = planned_calls_stop();
  wrong_count += report.wrong_count;
  wrong_count += (checkpoint_close(&their_run, NULL) != CHECKPOINT_OK);
  return failure_count + unit_test_report(OPEN, "the files that it refused", wrong_count == 0);
}

/** {@inheritdoc} */
size_t run_open_unit_tests(void) {
  size_t failure_count = check_opened_runs();
  failure_count += check_refused_files();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
