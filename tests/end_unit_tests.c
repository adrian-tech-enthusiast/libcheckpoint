/**
 * @file end_unit_tests.c
 * @brief Tests how a run ends: which parts are given, and what becomes of the file.
 */

/**
 * For unlink(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "end_unit_tests.h"
#include "kept_messages.h"
#include "test_files.h"

/**
 * How many parts the tests' run has, and the line at the top of its file.
 */
#define PART_COUNT 3
#define FIRST_LINE "seed: 7\n"

/**
 * What every message of the library begins with: its level and the source.
 */
#define MESSAGE_START "ERROR checkpoint: "

/**
 * The messages of a file that can't be written, and of one that can't be deleted.
 */
#define FULL_DISK_MESSAGE MESSAGE_START "cannot write '" TEST_PATH "': No space left on device.\n"
#define DELETE_MESSAGE MESSAGE_START "cannot delete '" TEST_PATH "': No such file or directory.\n"

/**
 * What the tests' run depends on.
 */
static const struct checkpoint_value test_values[] = {{"seed", "7"}};

/**
 * The tests' run.
 */
static const struct checkpoint_run test_run = {.path = TEST_PATH, .values = test_values, .value_count = 1, .part_count = PART_COUNT, .max_cell_count = 1};

/**
 * The cells of each part.
 */
static const char *const test_cells[] = {"a"};

/**
 * Take a part, whatever its cells are.
 *
 * @param size_t part
 *   The part's number.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 * @param void *context
 *   Nothing.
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
 * Start a new run in an empty folder.
 *
 * @return struct checkpoint*
 *   The open file, which the caller closes; NULL on failure.
 */
static struct checkpoint *start_run(void) {
  int prepare_status = test_files_prepare();
  return (prepare_status == 0) ? checkpoint_create(&test_run) : NULL;
}

/**
 * Compare which parts are given with those of a test.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 * @param const char *expected
 *   A '1' for each part that is given, and a '0' for every other.
 *
 * @return int
 *   The number of wrong answers.
 */
static int compare_given_parts(const struct checkpoint *checkpoint, const char *expected) {
  int wrong_count = 0;
  for (size_t part = 0; part < PART_COUNT; part++) {
    int is_given = checkpoint_has_part(checkpoint, part);
    wrong_count += is_given != expected[part] - '0';
  }
  return wrong_count;
}

/**
 * Ask which parts are given: in a new run, after a part, after a refused one, and in a run that
 * goes on.
 *
 * @return int
 *   The number of failures.
 */
static int check_given_parts(void) {
  struct checkpoint *checkpoint = start_run();
  int wrong_count = compare_given_parts(checkpoint, "000");
  int failures = unit_test_report("checkpoint_has_part()", wrong_count == 0, "a new run has none");
  wrong_count = checkpoint_add(checkpoint, 1, test_cells, 1);
  wrong_count += compare_given_parts(checkpoint, "010");
  failures += unit_test_report("checkpoint_has_part()", wrong_count == 0, "a part that was added");
  wrong_count = checkpoint_add(checkpoint, 2, test_cells, 2) != 1;
  wrong_count += compare_given_parts(checkpoint, "010");
  failures += unit_test_report("checkpoint_has_part()", wrong_count == 0, "a part that was refused isn't given");
  wrong_count = checkpoint_close(checkpoint);

  checkpoint = checkpoint_resume(&test_run, take_every_part, NULL);
  wrong_count += compare_given_parts(checkpoint, "010");
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_has_part(checkpoint, PART_COUNT);
  wrong_count += !kept_messages_are(MESSAGE_START "checkpoint_has_part() was asked for a part that the run doesn't have.\n");
  wrong_count += checkpoint_close(checkpoint);
  return failures + test_files_report("checkpoint_has_part()", wrong_count, FIRST_LINE "1,a\n", "a part of the file, and one that the run doesn't have");
}

/**
 * Finish a run that misses two parts, and then the same run with all of them.
 *
 * @return int
 *   The number of failures.
 */
static int check_finish(void) {
  struct checkpoint *checkpoint = start_run();
  int wrong_count = checkpoint_add(checkpoint, 1, test_cells, 1);
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_finish(checkpoint) != 1;
  wrong_count += !kept_messages_are(MESSAGE_START "cannot finish '" TEST_PATH "' with 2 of its 3 parts missing.\n");
  int failures = test_files_report("checkpoint_finish()", wrong_count, FIRST_LINE "1,a\n", "the file stays when parts are missing");

  // Parts of the file and new ones count alike.
  checkpoint = checkpoint_resume(&test_run, take_every_part, NULL);
  wrong_count = checkpoint_add(checkpoint, 0, test_cells, 1);
  wrong_count += checkpoint_add(checkpoint, 2, test_cells, 1);
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_finish(checkpoint);
  wrong_count += !kept_messages_are("");
  return failures + test_files_report("checkpoint_finish()", wrong_count, NULL, "the file of a complete run goes");
}

/**
 * End runs without a part: there is nothing to go on with, so the file goes.
 *
 * @return int
 *   The number of failures.
 */
static int check_no_part(void) {
  struct checkpoint *checkpoint = start_run();
  int wrong_count = checkpoint == NULL;
  wrong_count += checkpoint_close(checkpoint);
  int failures = test_files_report("checkpoint_close()", wrong_count, NULL, "the file of a run without a part goes");

  checkpoint = start_run();
  wrong_count = kept_messages_start();
  wrong_count += checkpoint_finish(checkpoint) != 1;
  wrong_count += !kept_messages_are(MESSAGE_START "cannot finish '" TEST_PATH "' with 3 of its 3 parts missing.\n");
  failures += test_files_report("checkpoint_finish()", wrong_count, NULL, "the file of a run without a part goes, and the run isn't complete");

  // A program that is killed at once leaves such a file.
  size_t count = 99;
  wrong_count = test_files_write(FIRST_LINE);
  wrong_count += checkpoint_count(TEST_PATH, &count) != CHECKPOINT_STOPPED || count != 0;
  checkpoint = checkpoint_resume(&test_run, take_every_part, NULL);
  wrong_count += checkpoint == NULL;
  wrong_count += checkpoint_close(checkpoint);
  return failures + test_files_report("checkpoint_close()", wrong_count, NULL, "a run that goes on without a part leaves no file");
}

/**
 * Calculate a run while the disk is full from its first part on.
 *
 * @param int is_finished
 *   1 to finish the run, and 0 to close it.
 *
 * @return int
 *   The number of failures.
 */
static int check_disk_that_is_full(int is_finished) {
  struct full_disk disk;
  struct checkpoint *checkpoint = start_run();
  int wrong_count = test_files_fill_disk(&disk, TEST_PATH);
  wrong_count += kept_messages_start();
  for (size_t part = 0; part < PART_COUNT; part++) {
    wrong_count += checkpoint_add(checkpoint, part, test_cells, 1) != 1;
  }
  test_files_empty_disk(&disk);
  wrong_count += compare_given_parts(checkpoint, "111");
  // The caller has all results. Only for a run that goes on, the file misses something.
  int status = (is_finished != 0) ? checkpoint_finish(checkpoint) : checkpoint_close(checkpoint);
  int expected_status = (is_finished != 0) ? 0 : 1;
  wrong_count += status != expected_status;
  wrong_count += !kept_messages_are(FULL_DISK_MESSAGE);
  const char *subject = (is_finished != 0) ? "checkpoint_finish()" : "checkpoint_close()";
  return test_files_report(subject, wrong_count, NULL, "a disk that is full from the first part on: one message, and no file is left");
}

/**
 * End runs whose file somebody else has deleted: one that is complete, and one without a part.
 *
 * @return int
 *   The number of failures.
 */
static int check_deleted_file(void) {
  struct checkpoint *checkpoint = start_run();
  int wrong_count = 0;
  for (size_t part = 0; part < PART_COUNT; part++) {
    wrong_count += checkpoint_add(checkpoint, part, test_cells, 1);
  }
  wrong_count += unlink(TEST_PATH) != 0;
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_finish(checkpoint) != 1;
  wrong_count += !kept_messages_are(DELETE_MESSAGE);
  int failures = test_files_report("checkpoint_finish()", wrong_count, NULL, "a file that can't be deleted");

  checkpoint = start_run();
  wrong_count = unlink(TEST_PATH) != 0;
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_close(checkpoint) != 1;
  wrong_count += !kept_messages_are(DELETE_MESSAGE);
  return failures + test_files_report("checkpoint_close()", wrong_count, NULL, "a file without a part that can't be deleted");
}

/** {@inheritdoc} */
int run_end_unit_tests(void) {
  int failures = check_given_parts();
  failures += check_finish();
  failures += check_no_part();
  failures += check_disk_that_is_full(0);
  failures += check_disk_that_is_full(1);
  failures += check_deleted_file();
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
