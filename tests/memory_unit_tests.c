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

/**
 * The file of the tests' run, before and after a part is added.
 */
#define FILE_BEFORE "seed: 7\n1,a,b\n"
#define FILE_AFTER FILE_BEFORE "0,a,b\n"

/**
 * What is logged when the file can't be read, because the memory is missing.
 */
#define READ_MESSAGE "ERROR checkpoint: cannot read '" TEST_PATH "': Cannot allocate memory.\n"

/**
 * How many parts the run has.
 */
#define PART_COUNT 3

/**
 * More rounds than a function asks for memory.
 */
#define MOST_ROUNDS 200

/**
 * The cells of each part.
 */
static const char *const test_cells[] = {"a", "b"};

/**
 * What the run depends on.
 */
static const struct checkpoint_value test_values[] = {{"seed", "7"}};

/**
 * The tests' run.
 */
static const struct checkpoint_run test_run = {.path = TEST_PATH, .values = test_values, .value_count = 1, .part_count = PART_COUNT, .max_cell_count = 2};

/**
 * Take every part: a checkpoint_taker.
 *
 * @param size_t part
 *   Not used.
 * @param const char *const *cells
 *   Not used.
 * @param size_t cell_count
 *   Not used.
 * @param void *context
 *   Not used.
 *
 * @return int
 *   0.
 */
static int take_every_part(size_t part, const char *const *cells, size_t cell_count, void *context) {
  (void)part;
  (void)cells;
  (void)cell_count;
  (void)context;
  return 0;
}

/**
 * Stop to keep the messages, and look whether a failure has given its reason, once.
 *
 * @param int is_done
 *   1 when the call went well, and 0 when it failed.
 *
 * @return int
 *   0 when there was one message for a failure, and none otherwise; else 1.
 */
static int compare_message_count(int is_done) {
  size_t count = kept_messages_count();
  size_t expected_count = (is_done != 0) ? 0 : 1;
  return (count == expected_count) ? 0 : 1;
}

/**
 * Start a new file: an allocator_job.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED when the function fails, and the earlier file is as it was.
 */
static enum allocator_job_result create_file(void *context) {
  (void)context;
  int wrong_count = test_files_write(FILE_BEFORE);
  wrong_count += kept_messages_start();
  struct checkpoint *checkpoint = checkpoint_overwrite(&test_run);
  int is_created = checkpoint != NULL;
  wrong_count += compare_message_count(is_created);
  wrong_count += !test_files_are((is_created != 0) ? "seed: 7\n" : FILE_BEFORE);
  wrong_count += checkpoint_close(checkpoint);
  if (wrong_count != 0) {
    return ALLOCATOR_JOB_WRONG;
  }
  return (is_created != 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Go on with a file: an allocator_job.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED when the function fails, and the file is as it was.
 */
static enum allocator_job_result resume_file(void *context) {
  (void)context;
  int wrong_count = test_files_write(FILE_BEFORE);
  wrong_count += kept_messages_start();
  struct checkpoint *checkpoint = checkpoint_resume(&test_run, take_every_part, NULL);
  int is_resumed = checkpoint != NULL;
  wrong_count += compare_message_count(is_resumed);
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
 * Add a part to an open file: an allocator_job. A round in which the file can't be opened
 * has failed too.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED when a function fails, and the file has the parts from before.
 */
static enum allocator_job_result add_part(void *context) {
  (void)context;
  int write_status = test_files_write(FILE_BEFORE);
  struct checkpoint *checkpoint = checkpoint_resume(&test_run, take_every_part, NULL);
  int is_added = checkpoint != NULL && checkpoint_add(checkpoint, 0, test_cells, 2) == 0;
  int close_status = checkpoint_close(checkpoint);
  int is_right = test_files_are((is_added != 0) ? FILE_AFTER : FILE_BEFORE);
  if (write_status != 0 || close_status != 0 || is_right == 0) {
    return ALLOCATOR_JOB_WRONG;
  }
  return (is_added != 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Count the parts of a file: an allocator_job.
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
   * @var allocator_job job.
   */
  allocator_job job;
};

/** {@inheritdoc} */
int run_memory_unit_tests(struct allocator_counter *counter) {
  static const struct memory_case cases[] = {
    {"checkpoint_overwrite()", create_file},
    {"checkpoint_resume()", resume_file},
    {"checkpoint_add()", add_part},
    {"checkpoint_count()", count_parts},
  };
  int prepare_status = test_files_prepare();
  int failures = unit_test_report("mkdir()", prepare_status == 0, "the folder of the tests");
  for (size_t i = 0; i < (sizeof(cases) / sizeof(cases[0])); i++) {
    struct allocator_counter_report report = allocator_counter_fail_each(counter, cases[i].job, NULL, MOST_ROUNDS);
    printf("%s asked for memory %zu times.\n", cases[i].name, report.failed_count);
    failures += unit_test_report(cases[i].name, report.failed_count > 0 && report.wrong_count == 0, "each request for memory fails once");
  }
  prepare_status = test_files_prepare();
  failures += test_files_report("unlink()", prepare_status, NULL, "the files of the tests are gone");
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
