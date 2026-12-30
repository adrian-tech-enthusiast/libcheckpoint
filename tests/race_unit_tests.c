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
 * @file race_unit_tests.c
 * @brief Tests what another program does in the middle of a call.
 */

/**
 * For unlink(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "kept_messages.h"
#include "planned_calls.h"
#include "race_unit_tests.h"
#include "test_files.h"
#include "test_run.h"

/**
 * The file that a call opens, and another one that takes its place meanwhile. The other one has
 * more parts, and is longer.
 */
#define OPENED_TEXT WIDE_LINES "1,opened\n"
#define OTHER_TEXT WIDE_LINES "0,other\n2,other\n3,other\n"

/**
 * A part that another program adds meanwhile.
 */
#define LATE_PART "2,late\n"

/**
 * The second start, while the first one looks for an earlier file.
 */
static struct checkpoint *second_run;

/**
 * Put another file in the place of the run's: an other_program_function.
 *
 * @return int
 *   How many things were wrong.
 */
static int replace_file(void) {
  int wrong_count = (unlink(TEST_PATH) != 0); // The library has it open, so the next one is another file.
  return wrong_count + test_files_write(OTHER_TEXT);
}

/**
 * Add a part to the run's file: an other_program_function.
 *
 * @return int
 *   How many things were wrong.
 */
static int add_late_part(void) {
  FILE *stream = fopen(TEST_PATH, "ab");
  if (stream == NULL) {
    return 1;
  }
  int write_status = fputs(LATE_PART, stream);
  int close_status = fclose(stream);
  return write_status < 0 || close_status != 0;
}

/**
 * Start the same run a second time: an other_program_function. Whether it gets the file, the
 * test sees in second_run.
 *
 * @return int
 *   0.
 */
static int start_second_run(void) {
  second_run = checkpoint_create(&short_run);
  return 0;
}

/**
 * Count the parts of a file while another program does something with it, between the opening
 * and the end of the reading.
 *
 * @param struct call_plan plan
 *   What it does, and when.
 * @param size_t expected_count
 *   How many parts have to come.
 * @param const char *expected_text
 *   What stands at the path afterwards.
 * @param const char *name
 *   Which check it is.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_count(struct call_plan plan, size_t expected_count, const char *expected_text, const char *name) {
  size_t count = 99;
  int wrong_count = test_files_write(OPENED_TEXT);
  planned_calls_start(plan);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_count(TEST_PATH, &count) != CHECKPOINT_STOPPED);
  wrong_count += (count != expected_count);
  wrong_count += !kept_messages_are("");
  struct call_report report = planned_calls_stop();
  wrong_count += report.wrong_count;
  return test_files_report("checkpoint_count()", wrong_count, expected_text, name);
}

/**
 * Go on with a file that is replaced when the library has looked at its path, but hasn't read it.
 * The run has the parts of the file that it opened, and learns at its end that another one stands
 * there. That one stays as it is.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_replaced_run(void) {
  struct taken_parts parts = {.count = 0};
  int wrong_count = test_files_write(OPENED_TEXT);
  planned_calls_start((struct call_plan){.seek_number = 2, .seek_program = replace_file});
  wrong_count += kept_messages_start();
  struct checkpoint *checkpoint = test_run_resume_wide(&parts);
  struct call_report report = planned_calls_stop();
  wrong_count += report.wrong_count;
  wrong_count += parts.count != 1 || strcmp(parts.cells[1], "opened|") != 0;
  wrong_count += (checkpoint_close(checkpoint) != 1);
  wrong_count += !kept_messages_are(MESSAGE_START "'" TEST_PATH "' isn't the file of this run any more.\n");
  return test_files_report("checkpoint_resume()", wrong_count, OTHER_TEXT, "the file is replaced behind the opening");
}

/**
 * Start a run where there is no file, and start it again when the first start has just seen that.
 * One of them gets the file, and the other one is refused.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_two_starts(void) {
  test_files_clear();
  second_run = NULL;
  planned_calls_start((struct call_plan){.look_program = start_second_run});
  int wrong_count = kept_messages_start();
  struct checkpoint *checkpoint = checkpoint_create(&short_run);
  struct call_report report = planned_calls_stop();
  wrong_count += (report.look_count != 1);
  wrong_count += checkpoint == NULL || second_run != NULL;
  wrong_count += !kept_messages_are(MESSAGE_START "'" TEST_PATH "' is in use by this program or another one.\n");
  int failure_count = test_files_report("checkpoint_create()", wrong_count, SHORT_LINE, "two starts at the same moment, and one gets the file");
  int close_status = checkpoint_close(checkpoint);
  close_status += checkpoint_close(second_run);
  return failure_count + unit_test_report("checkpoint_close()", close_status == 0, "the file of the start that got it");
}

/** {@inheritdoc} */
int run_race_unit_tests(void) {
  const struct call_plan replaced = {.seek_number = 2, .seek_program = replace_file};
  const struct call_plan grown = {.seek_number = 3, .seek_program = add_late_part};
  int failure_count = check_count(replaced, 1, OTHER_TEXT, "the file is replaced behind the opening, and the opened one counts");
  failure_count += check_count(grown, 2, OPENED_TEXT LATE_PART, "a part is added between the question for the length and the reading");
  failure_count += check_replaced_run();
  failure_count += check_two_starts();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
