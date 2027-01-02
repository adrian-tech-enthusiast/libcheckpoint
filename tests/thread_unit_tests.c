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
 * @file thread_unit_tests.c
 * @brief Tests several threads that add parts to the same run, and the lock that they share.
 */

#include <stdbool.h>
#include <string.h>
#include <str_number.h>
#include <test.h>
#include <test_threads.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "test_errors.h"
#include "test_run.h"
#include "thread_unit_tests.h"
#include "watched_lock.h"

/**
 * How many threads there are, and how many parts each one adds alone.
 */
#define THREAD_COUNT 8
#define OWN_PART_COUNT 250

/**
 * The part that every thread tries to add. Only one of them can.
 */
#define SHARED_PART (THREAD_COUNT * OWN_PART_COUNT)

/**
 * The run of the threads: the number of its parts, and the cells of each one.
 */
#define THREAD_RUN_PART_COUNT (SHARED_PART + 1)
#define THREAD_RUN_CELL_COUNT 2

/**
 * The second cell of each part. It makes a line long enough for two lines to get mixed.
 */
#define LONG_TEXT "a cell, in quotes: 0123456789 0123456789 0123456789 0123456789 0123456789"

/**
 * What a thread works with.
 */
struct adding_thread {

  /**
   * The open run of all threads.
   *
   * @var struct checkpoint *checkpoint.
   */
  struct checkpoint *checkpoint;

  /**
   * The first part of this thread. The next ones follow in steps of THREAD_COUNT.
   *
   * @var size_t first_part.
   */
  size_t first_part;

  /**
   * Whether this thread added the shared part.
   *
   * @var bool has_shared_part.
   */
  bool has_shared_part;
};

/**
 * Add a part whose first cell is its number.
 *
 * @param struct checkpoint *checkpoint
 *   The open run.
 * @param size_t part
 *   The part.
 *
 * @return enum checkpoint_status
 *   The answer of checkpoint_add().
 */
static enum checkpoint_status add_numbered_part(struct checkpoint *checkpoint, size_t part) {
  char number[STR_SIZE_TEXT_SIZE];
  str_write_size(part, number);
  const char *const cells[] = {number, LONG_TEXT};
  return checkpoint_add(checkpoint, part, cells, THREAD_RUN_CELL_COUNT, NULL);
}

/**
 * Ask how many parts are missing, while other threads add theirs.
 *
 * @param const struct checkpoint *checkpoint
 *   The open run.
 * @param size_t most_count
 *   How many can be missing at most, after the parts that this thread has added.
 *
 * @return bool
 *   True when the count and the status fit; otherwise false.
 */
static bool has_right_count(const struct checkpoint *checkpoint, size_t most_count) {
  size_t count = 0;
  enum checkpoint_status status = checkpoint_find_missing_parts(checkpoint, NULL, 0, &count);
  enum checkpoint_status expected = (count == 0) ? CHECKPOINT_OK : CHECKPOINT_NO_ROOM;
  return status == expected && count <= most_count;
}

/**
 * Add the parts of one thread, ask for each one before and behind it, and ask each time how many
 * are missing: a unit_test_thread_function.
 *
 * @param void *context
 *   The struct adding_thread.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t add_own_parts(void *context) {
  struct adding_thread *thread = context;
  size_t wrong_count = 0;
  size_t most_missing = THREAD_RUN_PART_COUNT;
  for (size_t part = thread->first_part; part < SHARED_PART; part += THREAD_COUNT) {
    wrong_count += checkpoint_has_part(thread->checkpoint, part);
    wrong_count += (add_numbered_part(thread->checkpoint, part) != CHECKPOINT_OK);
    wrong_count += !checkpoint_has_part(thread->checkpoint, part);
    most_missing--;
    wrong_count += !has_right_count(thread->checkpoint, most_missing);
  }
  enum checkpoint_status status = add_numbered_part(thread->checkpoint, SHARED_PART);
  thread->has_shared_part = (status == CHECKPOINT_OK);
  wrong_count += status != CHECKPOINT_OK && status != CHECKPOINT_BAD_ARGUMENT;
  return wrong_count;
}

/**
 * Count the parts of the file that are right: a checkpoint_take_function.
 *
 * @param size_t part
 *   The part.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 * @param void *context
 *   A size_t with the number of parts that came.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when the cells are those of this part; otherwise CHECKPOINT_WRONG_FORM.
 */
static enum checkpoint_status count_numbered_part(size_t part, const char *const *cells, size_t cell_count, void *context) {
  size_t *count = context;
  size_t number = 0;
  (*count)++;
  if (cell_count != THREAD_RUN_CELL_COUNT || strcmp(cells[1], LONG_TEXT) != 0) {
    return CHECKPOINT_WRONG_FORM;
  }
  size_t length = strlen(cells[0]);
  enum str_status status = str_parse_plain_size(cells[0], length, &number);
  return (status == STR_OK && number == part) ? CHECKPOINT_OK : CHECKPOINT_WRONG_FORM;
}

/**
 * Let every thread add its parts to the same run, and read them back.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_threads(void) {
  struct checkpoint_run run = short_run;
  run.part_count = THREAD_RUN_PART_COUNT;
  run.max_cell_count = THREAD_RUN_CELL_COUNT;
  checked_files_clear();
  watched_lock_start(false);
  struct checkpoint *checkpoint = checkpoint_create(&run, NULL);
  struct adding_thread threads[THREAD_COUNT];
  void *contexts[THREAD_COUNT];
  for (size_t i = 0; i < THREAD_COUNT; i++) {
    threads[i] = (struct adding_thread){.checkpoint = checkpoint, .first_part = i};
    contexts[i] = &threads[i];
  }
  size_t wrong_count = unit_test_run_threads(add_own_parts, contexts, THREAD_COUNT);
  size_t shared_count = 0;
  for (size_t i = 0; i < THREAD_COUNT; i++) {
    shared_count += threads[i].has_shared_part ? 1 : 0;
  }
  wrong_count += (shared_count != 1);
  size_t missing_count = 1;
  wrong_count += checkpoint_find_missing_parts(checkpoint, NULL, 0, &missing_count) != CHECKPOINT_OK || missing_count != 0;
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  struct lock_report report = watched_lock_stop();
  wrong_count += report.open_write_count != 0 || report.taken_count != report.returned_count;
  size_t failure_count = unit_test_report("checkpoint_add()", "eight threads add their parts at the same time, and one of them the shared one", wrong_count == 0);

  size_t taken_count = 0;
  checkpoint = checkpoint_resume(&run, count_numbered_part, &taken_count, NULL);
  wrong_count = checkpoint == NULL || taken_count != THREAD_RUN_PART_COUNT;
  wrong_count += (checkpoint_finish(&checkpoint, NULL) != CHECKPOINT_OK);
  return failure_count + unit_test_report("checkpoint_resume()", "each part of the eight threads is there once, with its own cells", wrong_count == 0);
}

/**
 * Look at the lock of one run: each call that uses the parts takes it once, and the end frees it.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_lock(void) {
  static const char *const cells[] = {"a"};
  watched_lock_start(false);
  struct checkpoint *checkpoint = test_run_start_short();
  size_t count = 0;
  size_t wrong_count = (checkpoint_add(checkpoint, 1, cells, 1, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_add(checkpoint, 1, cells, 1, NULL) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += !checkpoint_has_part(checkpoint, 1);
  wrong_count += checkpoint_find_missing_parts(checkpoint, NULL, 0, &count) != CHECKPOINT_NO_ROOM || count != 2;
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  struct lock_report report = watched_lock_stop();
  wrong_count += report.taken_count != 4 || report.returned_count != 4;
  wrong_count += report.made_count != 1 || report.freed_count != 1;
  wrong_count += (report.open_write_count != 0);
  return unit_test_report("three functions", "each one takes the lock of the run, and gives it back", wrong_count == 0);
}

/**
 * Start a run while the system refuses each new lock.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refused_lock(void) {
  static const struct expected_error no_memory = {CHECKPOINT_NO_MEMORY, CHECKPOINT_STEP_NONE, 0, 0, "there is not enough memory."};
  size_t wrong_count = checked_files_write(SHORT_LINE "1,a\n");
  watched_lock_start(true);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (test_run_resume_short(&error) != NULL);
  struct lock_report report = watched_lock_stop();
  wrong_count += report.made_count != 0 || report.freed_count != 0;
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_memory);
  return checked_files_report("checkpoint_resume()", wrong_count, SHORT_LINE "1,a\n", "the system refuses the lock for the threads");
}

/** {@inheritdoc} */
size_t run_thread_unit_tests(void) {
  size_t failure_count = check_threads();
  failure_count += check_lock();
  failure_count += check_refused_lock();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
