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
 * @file memory_unit_tests.c
 * @brief Tests every function without memory.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <allocator_counter.h>
#include <allocator_counter_failures.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "memory_unit_tests.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * The file of the tests' run, before and after a part is added.
 */
#define FILE_BEFORE SHORT_LINE "1,a\n"
#define FILE_AFTER FILE_BEFORE "0,a\n"

/**
 * The most requests for memory of a function, with those of the libraries under it: enough for
 * later versions of them too.
 */
#define MOST_REQUESTS 100

/**
 * The cells of each part.
 */
static const char *const test_cells[] = {"a"};

/**
 * Look whether a call without memory has said so, and whether a call that went well has said
 * nothing. Missing memory has one sentence, wherever it is missing.
 *
 * @param const struct checkpoint_error *error
 *   The error of the call.
 * @param bool is_done
 *   Whether the call went well.
 *
 * @return size_t
 *   0 when it is so; otherwise 1.
 */
static size_t compare_error(const struct checkpoint_error *error, bool is_done) {
  static const struct expected_error no_memory = {CHECKPOINT_NO_MEMORY, CHECKPOINT_STEP_NONE, 0, 0, "there is not enough memory."};
  if (is_done) {
    return !test_errors_is_clear(error);
  }
  return !test_errors_has(error, TEST_PATH, &no_memory);
}

/**
 * Start a new file: an allocator_job_function.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED when the function fails, and the earlier file is as it was.
 */
static enum allocator_job_result create_file(void *context) {
  (void)context;
  struct checkpoint_error error = test_errors_spoil();
  size_t wrong_count = checked_files_write(FILE_BEFORE);
  struct checkpoint *checkpoint = checkpoint_overwrite(&short_run, &error);
  bool is_created = (checkpoint != NULL);
  wrong_count += compare_error(&error, is_created);
  wrong_count += !checked_files_are(is_created ? SHORT_LINE : FILE_BEFORE);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  if (wrong_count != 0) {
    return ALLOCATOR_JOB_WRONG;
  }
  return is_created ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Go on with a file: an allocator_job_function.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED when the function fails, and the file is as it was.
 */
static enum allocator_job_result resume_file(void *context) {
  (void)context;
  struct checkpoint_error error = test_errors_spoil();
  size_t wrong_count = checked_files_write(FILE_BEFORE);
  struct checkpoint *checkpoint = test_run_resume_short(&error);
  bool is_resumed = (checkpoint != NULL);
  wrong_count += compare_error(&error, is_resumed);
  if (is_resumed) {
    wrong_count += checkpoint_has_part(checkpoint, 0) || !checkpoint_has_part(checkpoint, 1);
  }
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  wrong_count += !checked_files_are(FILE_BEFORE);
  if (wrong_count != 0) {
    return ALLOCATOR_JOB_WRONG;
  }
  return is_resumed ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Begin a run where there is no file with the call that could also go on: an
 * allocator_job_function.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED when the function fails, and there is still no file.
 */
static enum allocator_job_result open_new_file(void *context) {
  (void)context;
  struct checkpoint_error error = test_errors_spoil();
  checked_files_clear();
  struct checkpoint *checkpoint = checkpoint_open(&short_run, test_run_take_any, NULL, &error);
  bool is_open = (checkpoint != NULL);
  size_t wrong_count = compare_error(&error, is_open);
  wrong_count += !checked_files_are(is_open ? SHORT_LINE : NULL);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  if (wrong_count != 0) {
    return ALLOCATOR_JOB_WRONG;
  }
  return is_open ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Collect a part, and add it: an allocator_job_function.
 *
 * @param void *context
 *   The struct checkpoint * of the open run.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED when the function fails, and the part isn't given.
 */
static enum allocator_job_result add_collected_part(void *context) {
  struct checkpoint *checkpoint = context;
  size_t part_number = 0;
  while (checkpoint_has_part(checkpoint, part_number)) {
    part_number++;
  }

  // The long cell doesn't fit into the first room.
  const char *long_cell = test_run_long_cell();
  struct checkpoint_error error = test_errors_spoil();
  struct checkpoint_part part = checkpoint_part_start(checkpoint, part_number);
  checkpoint_part_add_text(&part, long_cell);
  enum checkpoint_status status = checkpoint_part_finish(&part, &error);
  bool is_added = (status == CHECKPOINT_OK);
  size_t wrong_count = !is_added && status != CHECKPOINT_NO_MEMORY;
  wrong_count += compare_error(&error, is_added);
  wrong_count += (checkpoint_has_part(checkpoint, part_number) != is_added);
  if (wrong_count != 0) {
    return ALLOCATOR_JOB_WRONG;
  }
  return is_added ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Collect a part while there is not enough memory, in both ways. The run stays open all the time.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_collecting(void) {
  struct checkpoint_run run = short_run;
  run.part_count = MOST_REQUESTS;
  checked_files_clear();
  struct checkpoint *checkpoint = checkpoint_create(&run, NULL);
  struct allocator_counter *counter = allocator_counter_of_program();
  const struct allocator_counter_job counted_job = {.run = add_collected_part, .context = checkpoint, .most_rounds = MOST_REQUESTS};
  struct allocator_counter_result result = allocator_counter_fail_both_ways(counter, &counted_job);
  enum checkpoint_status status = checkpoint_close(&checkpoint, NULL);
  return unit_test_report("checkpoint_part_finish()", result.text, result.is_right && status == CHECKPOINT_OK);
}

/**
 * Count the parts of a file: an allocator_job_function.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED when the function fails, and gives no number.
 */
static enum allocator_job_result count_parts(void *context) {
  (void)context;
  struct checkpoint_error error = test_errors_spoil();
  size_t count = 99;
  size_t wrong_count = checked_files_write(FILE_BEFORE);
  enum checkpoint_count_status status = checkpoint_count(TEST_PATH, &count, &error);
  bool is_counted = (status == CHECKPOINT_STOPPED_RUN);
  wrong_count += compare_error(&error, is_counted);
  if (wrong_count == 0 && is_counted && count == 1) {
    return ALLOCATOR_JOB_DONE;
  }
  bool is_refused = status == CHECKPOINT_COUNT_FAILED && count == SIZE_MAX;
  return (wrong_count == 0 && is_refused) ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_WRONG;
}

/**
 * A function that has to do without memory.
 */
struct memory_case {

  /**
   * Its name.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The job that calls it.
   *
   * @var allocator_job_function job.
   */
  allocator_job_function job;
};

/**
 * Call a function with too little memory in both ways.
 *
 * @param const struct memory_case *test
 *   The function.
 *
 * @return size_t
 *   The number of failed checks: 0 or 1.
 */
static size_t check_case(const struct memory_case *test) {
  struct allocator_counter *counter = allocator_counter_of_program();
  const struct allocator_counter_job counted_job = {.run = test->job, .most_rounds = MOST_REQUESTS};
  struct allocator_counter_result result = allocator_counter_fail_both_ways(counter, &counted_job);
  return unit_test_report(test->name, result.text, result.is_right);
}

/**
 * Add a part while there is no memory at all.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_adding(void) {
  struct allocator_counter *counter = allocator_counter_of_program();
  size_t wrong_count = checked_files_write(FILE_BEFORE);
  struct checkpoint *checkpoint = test_run_resume_short(NULL);
  allocator_counter_fail_from(counter, 1);
  wrong_count += (checkpoint_add(checkpoint, 0, test_cells, 1, NULL) != CHECKPOINT_OK);
  allocator_counter_fail_none(counter);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_add()", wrong_count, FILE_AFTER, "it needs no memory");
}

/** {@inheritdoc} */
size_t run_memory_unit_tests(void) {
  static const struct memory_case cases[] = {
    {"checkpoint_overwrite()", create_file},
    {"checkpoint_resume()", resume_file},
    {"checkpoint_open() without a file", open_new_file},
    {"checkpoint_count()", count_parts},
  };
  size_t failure_count = check_adding();
  failure_count += check_collecting();
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    failure_count += check_case(&cases[i]);
  }
  checked_files_clear(); // The last test's file.
  return failure_count;
}
