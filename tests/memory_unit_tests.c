/**
 * @file memory_unit_tests.c
 * @brief Tests every function without memory.
 */

#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_counter.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "kept_messages.h"
#include "memory_unit_tests.h"
#include "test_files.h"
#include "test_run.h"

/**
 * The file of the tests' run, before and after a part is added.
 */
#define FILE_BEFORE SHORT_LINE "1,a\n"
#define FILE_AFTER FILE_BEFORE "0,a\n"

/**
 * What is logged when the file can't be read, because the memory is missing.
 */
#define READ_MESSAGE "ERROR checkpoint: cannot read '" TEST_PATH "': Cannot allocate memory.\n"

/**
 * The room for what is said about one function.
 */
#define NAME_SIZE (ALLOCATOR_COUNTER_TEXT_SIZE + 40)

/**
 * The cells of each part.
 */
static const char *const test_cells[] = {"a"};

/**
 * Stop to keep the messages, and look whether a call that failed has given one of its
 * reasons, once. A call that went well gives none.
 *
 * @param int is_done
 *   1 when the call went well, and 0 when it failed.
 * @param const char *const *reasons
 *   The reasons that it can have without memory.
 * @param size_t reason_count
 *   How many there are.
 *
 * @return int
 *   0 when it is so; otherwise 1.
 */
static int compare_message(int is_done, const char *const *reasons, size_t reason_count) {
  if (is_done != 0) {
    return !kept_messages_are("");
  }
  return !kept_messages_are_one_of(reasons, reason_count);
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
  static const char *const reasons[] = {
    "the memory is missing.",
    "cannot start the '.unfinished' file of '" TEST_PATH "': Cannot allocate memory.",
  };
  (void)context;
  int wrong_count = test_files_write(FILE_BEFORE);
  wrong_count += kept_messages_start();
  struct checkpoint *checkpoint = checkpoint_overwrite(&short_run);
  int is_created = checkpoint != NULL;
  wrong_count += compare_message(is_created, reasons, sizeof(reasons) / sizeof(reasons[0]));
  wrong_count += !test_files_are((is_created != 0) ? SHORT_LINE : FILE_BEFORE);
  wrong_count += checkpoint_close(checkpoint);
  if (wrong_count != 0) {
    return ALLOCATOR_JOB_WRONG;
  }
  return (is_created != 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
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
  static const char *const reasons[] = {
    "the memory is missing.",
    "cannot read '" TEST_PATH "': Cannot allocate memory.",
    "cannot go on with '" TEST_PATH "': its line 2 can't be read: there is no memory left.",
    "cannot go on with '" TEST_PATH "': its line 2 can't be read: there is no memory left for the record.",
  };
  (void)context;
  int wrong_count = test_files_write(FILE_BEFORE);
  wrong_count += kept_messages_start();
  struct checkpoint *checkpoint = test_run_resume_short();
  int is_resumed = checkpoint != NULL;
  wrong_count += compare_message(is_resumed, reasons, sizeof(reasons) / sizeof(reasons[0]));
  if (is_resumed != 0) {
    wrong_count += checkpoint_has_part(checkpoint, 0) || !checkpoint_has_part(checkpoint, 1);
  }
  wrong_count += checkpoint_close(checkpoint);
  wrong_count += !test_files_are(FILE_BEFORE);
  if (wrong_count != 0) {
    return ALLOCATOR_JOB_WRONG;
  }
  return (is_resumed != 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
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
  size_t count = 99;
  int wrong_count = test_files_write(FILE_BEFORE);
  wrong_count += kept_messages_start();
  enum checkpoint_status status = checkpoint_count(TEST_PATH, &count);
  int is_counted = status == CHECKPOINT_STOPPED;
  // Only the text of the file needs memory.
  wrong_count += !kept_messages_are((is_counted != 0) ? "" : READ_MESSAGE);
  if (wrong_count == 0 && is_counted != 0 && count == 1) {
    return ALLOCATOR_JOB_DONE;
  }
  int is_refused = status == CHECKPOINT_FAILURE && count == 0;
  return (wrong_count == 0 && is_refused != 0) ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_WRONG;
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

  /**
   * How often it asks for memory, with what the libraries under it need.
   *
   * @var size_t request_count.
   */
  size_t request_count;
};

/**
 * Report whether a function has told each time that its memory was missing.
 *
 * @param const struct memory_case *test
 *   The function.
 * @param const struct allocator_counter_report *report
 *   What the counter has seen.
 * @param const char *way
 *   How the requests failed, for the line of the check.
 *
 * @return int
 *   The number of failed checks: 0 or 1.
 */
static int report_failures(const struct memory_case *test, const struct allocator_counter_report *report, const char *way) {
  char text[ALLOCATOR_COUNTER_TEXT_SIZE];
  int is_right = allocator_counter_describe(report, test->request_count, text, sizeof(text));
  char name[NAME_SIZE];
  (void)snprintf(name, sizeof(name), "%s, each one %s", text, way);  // The room is enough for both.
  return unit_test_report(test->name, is_right, name);
}

/**
 * Call a function with too little memory in both ways. The last round of each has enough.
 *
 * @param const struct memory_case *test
 *   The function.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_case(const struct memory_case *test) {
  struct allocator_counter *counter = allocator_counter_of_program();
  struct allocator_counter_report report = allocator_counter_fail_each(counter, test->job, NULL, test->request_count + 1);
  int failure_count = report_failures(test, &report, "alone");
  report = allocator_counter_fail_from_each(counter, test->job, NULL, test->request_count + 1);
  return failure_count + report_failures(test, &report, "with all after it");
}

/**
 * Add a part while there is no memory at all.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_adding(void) {
  struct allocator_counter *counter = allocator_counter_of_program();
  int wrong_count = test_files_write(FILE_BEFORE);
  struct checkpoint *checkpoint = test_run_resume_short();
  allocator_counter_fail_from(counter, 1);
  wrong_count += checkpoint_add(checkpoint, 0, test_cells, 1);
  allocator_counter_fail_none(counter);
  wrong_count += checkpoint_close(checkpoint);
  return test_files_report("checkpoint_add()", wrong_count, FILE_AFTER, "it needs no memory");
}

/** {@inheritdoc} */
int run_memory_unit_tests(void) {
  static const struct memory_case cases[] = {
    {"checkpoint_overwrite()", create_file, 9},
    {"checkpoint_resume()", resume_file, 9},
    {"checkpoint_count()", count_parts, 1},
  };
  int failure_count = check_adding();
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    failure_count += check_case(&cases[i]);
  }
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
