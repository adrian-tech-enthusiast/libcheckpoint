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
 * @file end_unit_tests.c
 * @brief Tests how a run ends: which parts are given, and what becomes of the file.
 */

/**
 * For the functions for links and folders, which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "end_unit_tests.h"
#include "kept_messages.h"
#include "planned_calls.h"
#include "test_files.h"
#include "test_run.h"

/**
 * The file of the short run with every part, and the file of another run at the same path.
 */
#define COMPLETE_TEXT SHORT_LINE "0,a\n1,a\n2,a\n"
#define OTHER_TEXT "seed: 8\n0,other\n"

/**
 * The messages of a path without a file, and of one with another file.
 */
#define NO_FILE_MESSAGE MESSAGE_START "cannot find '" TEST_PATH "': No such file or directory.\n"
#define OTHER_FILE_MESSAGE MESSAGE_START "'" TEST_PATH "' isn't the file of this run any more.\n"

/**
 * Where the run's file is when it was moved, or when a link leads to it, and another folder.
 */
#define MOVED_PATH "moved.txt"
#define OTHER_FOLDER "elsewhere"

/**
 * The cells of each part.
 */
static const char *const test_cells[] = {"a"};

/**
 * Compare which parts are given with those of a test.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 * @param const char *expected
 *   A '1' for each part that is given, and a '0' for every other.
 *
 * @return int
 *   How many things were wrong.
 */
static int compare_given_parts(const struct checkpoint *checkpoint, const char *expected) {
  int wrong_count = (checkpoint == NULL);
  for (size_t part = 0; part < SHORT_PART_COUNT; part++) {
    int is_given = checkpoint_has_part(checkpoint, part);
    wrong_count += (is_given != expected[part] - '0');
  }
  return wrong_count;
}

/**
 * Ask which parts are given: in a new run, after a part, and after a refused one.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_parts_of_new_run(void) {
  struct checkpoint *checkpoint = test_run_start_short();
  int wrong_count = compare_given_parts(checkpoint, "000");
  int failure_count = unit_test_report("checkpoint_has_part()", wrong_count == 0, "a new run has none");
  wrong_count = (checkpoint_add(checkpoint, 1, test_cells, 1) != CHECKPOINT_PART_WRITTEN);
  wrong_count += compare_given_parts(checkpoint, "010");
  failure_count += unit_test_report("checkpoint_has_part()", wrong_count == 0, "a part that was added");
  wrong_count = (checkpoint_add(checkpoint, 2, test_cells, 2) != CHECKPOINT_PART_REFUSED);
  wrong_count += compare_given_parts(checkpoint, "010");
  wrong_count += checkpoint_close(checkpoint);
  return failure_count + test_files_report("checkpoint_has_part()", wrong_count, SHORT_LINE "1,a\n", "a part that was refused isn't given");
}

/**
 * Ask a run that goes on which parts are given.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_parts_of_old_run(void) {
  int wrong_count = test_files_write(SHORT_LINE "1,a\n");
  struct checkpoint *checkpoint = test_run_resume_short();
  wrong_count += compare_given_parts(checkpoint, "010");
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_has_part(checkpoint, SHORT_PART_COUNT);
  wrong_count += !kept_messages_are(MESSAGE_START "checkpoint_has_part() was asked for a part that the run doesn't have.\n");
  wrong_count += checkpoint_close(checkpoint);
  return test_files_report("checkpoint_has_part()", wrong_count, SHORT_LINE "1,a\n", "a part of the file, and one that the run doesn't have");
}

/**
 * Finish a run that misses two parts.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_incomplete_run(void) {
  struct checkpoint *checkpoint = test_run_start_short();
  int wrong_count = (checkpoint_add(checkpoint, 1, test_cells, 1) != CHECKPOINT_PART_WRITTEN);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_finish(checkpoint) != 1);
  wrong_count += !kept_messages_are(MESSAGE_START "cannot finish '" TEST_PATH "' with 2 of its 3 parts missing.\n");
  return test_files_report("checkpoint_finish()", wrong_count, SHORT_LINE "1,a\n", "the file stays when parts are missing");
}

/**
 * Finish a run that misses only its last part.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_run_without_last_part(void) {
  int wrong_count = test_files_write(SHORT_LINE "1,a\n0,a\n");
  struct checkpoint *checkpoint = test_run_resume_short();
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_finish(checkpoint) != 1);
  wrong_count += !kept_messages_are(MESSAGE_START "cannot finish '" TEST_PATH "' with 1 of its 3 parts missing.\n");
  return test_files_report("checkpoint_finish()", wrong_count, SHORT_LINE "1,a\n0,a\n", "the file stays when only the last part is missing");
}

/**
 * Finish a run that has every part. Those of the file and new ones count alike.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_complete_run(void) {
  int wrong_count = test_files_write(SHORT_LINE "1,a\n");
  struct checkpoint *checkpoint = test_run_resume_short();
  wrong_count += (checkpoint_add(checkpoint, 0, test_cells, 1) != CHECKPOINT_PART_WRITTEN);
  wrong_count += (checkpoint_add(checkpoint, 2, test_cells, 1) != CHECKPOINT_PART_WRITTEN);
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_finish(checkpoint);
  wrong_count += !kept_messages_are("");
  return test_files_report("checkpoint_finish()", wrong_count, NULL, "the file of a complete run goes");
}

/**
 * End new runs without a part: there is nothing to go on with, so the file goes.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_new_run_without_part(void) {
  struct checkpoint *checkpoint = test_run_start_short();
  int wrong_count = (checkpoint == NULL);
  wrong_count += checkpoint_close(checkpoint);
  int failure_count = test_files_report("checkpoint_close()", wrong_count, NULL, "the file of a run without a part goes");
  checkpoint = test_run_start_short();
  wrong_count = kept_messages_start();
  wrong_count += (checkpoint_finish(checkpoint) != 1);
  wrong_count += !kept_messages_are(MESSAGE_START "cannot finish '" TEST_PATH "' with 3 of its 3 parts missing.\n");
  return failure_count + test_files_report("checkpoint_finish()", wrong_count, NULL, "the file of a run without a part goes, and the run isn't complete");
}

/**
 * Go on with a file without a part, as a program leaves it that is killed at once.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_old_run_without_part(void) {
  size_t count = 99;
  int wrong_count = test_files_write(SHORT_LINE);
  wrong_count += checkpoint_count(TEST_PATH, &count) != CHECKPOINT_STOPPED || count != 0;
  struct checkpoint *checkpoint = test_run_resume_short();
  wrong_count += (checkpoint == NULL);
  wrong_count += checkpoint_close(checkpoint);
  return test_files_report("checkpoint_close()", wrong_count, NULL, "a run that goes on without a part leaves no file");
}

/**
 * A way to end a run.
 */
struct run_end {

  /**
   * What it is, for the report.
   *
   * @var const char *subject.
   */
  const char *subject;

  /**
   * The function that ends it.
   *
   * @var end_run_function end_run.
   */
  end_run_function end_run;

  /**
   * How many parts the run has by then.
   *
   * @var size_t part_count.
   */
  size_t part_count;

  /**
   * What the file holds by then.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * What the file holds afterwards; NULL when it is deleted.
   *
   * @var const char *kept_text.
   */
  const char *kept_text;
};

/**
 * Add the first parts of a run.
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part_count
 *   How many.
 *
 * @return int
 *   How many could not be added.
 */
static int add_parts(struct checkpoint *checkpoint, size_t part_count) {
  int wrong_count = 0;
  for (size_t part = 0; part < part_count; part++) {
    wrong_count += (checkpoint_add(checkpoint, part, test_cells, 1) != CHECKPOINT_PART_WRITTEN);
  }
  return wrong_count;
}

/**
 * End a run that can't end well. It has to fail, with one message.
 *
 * @param const struct run_end *end
 *   How the run ends.
 * @param struct checkpoint *checkpoint
 *   The open file, which is closed.
 * @param const char *message
 *   The message.
 *
 * @return int
 *   How many things were wrong.
 */
static int end_with_failure(const struct run_end *end, struct checkpoint *checkpoint, const char *message) {
  int wrong_count = kept_messages_start();
  wrong_count += (end->end_run(checkpoint) != 1);
  return wrong_count + !kept_messages_are(message);
}

/**
 * End a run after somebody has deleted its file.
 *
 * @param const struct run_end *end
 *   How the run ends.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_deleted_file(const struct run_end *end) {
  struct checkpoint *checkpoint = test_run_start_short();
  int wrong_count = add_parts(checkpoint, end->part_count);
  wrong_count += (unlink(TEST_PATH) != 0);
  wrong_count += end_with_failure(end, checkpoint, NO_FILE_MESSAGE);
  return test_files_report(end->subject, wrong_count, NULL, "a file that somebody has deleted");
}

/**
 * End a run after somebody has deleted its file, and another run has started at the same path.
 *
 * @param const struct run_end *end
 *   How the run ends.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_other_file(const struct run_end *end) {
  struct checkpoint *checkpoint = test_run_start_short();
  int wrong_count = add_parts(checkpoint, end->part_count);
  wrong_count += (unlink(TEST_PATH) != 0);
  wrong_count += test_files_write(OTHER_TEXT);
  wrong_count += end_with_failure(end, checkpoint, OTHER_FILE_MESSAGE);
  return test_files_report(end->subject, wrong_count, OTHER_TEXT, "the file of another run at the same path stays");
}

/**
 * End a run after somebody has given its file another name.
 *
 * @param const struct run_end *end
 *   How the run ends.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_moved_file(const struct run_end *end) {
  struct checkpoint *checkpoint = test_run_start_short();
  int wrong_count = add_parts(checkpoint, end->part_count);
  wrong_count += (rename(TEST_PATH, MOVED_PATH) != 0);
  wrong_count += end_with_failure(end, checkpoint, NO_FILE_MESSAGE);
  wrong_count += !test_files_hold(MOVED_PATH, end->text);
  wrong_count += (unlink(MOVED_PATH) != 0);
  return test_files_report(end->subject, wrong_count, NULL, "a file that somebody has moved stays where it is");
}

/**
 * End a run with a relative path after the program has changed its folder.
 *
 * @param const struct run_end *end
 *   How the run ends.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_changed_folder(const struct run_end *end) {
  struct checkpoint *checkpoint = test_run_start_short();
  int wrong_count = add_parts(checkpoint, end->part_count);
  wrong_count += (mkdir(OTHER_FOLDER, 0777) != 0);
  wrong_count += (chdir(OTHER_FOLDER) != 0);
  wrong_count += end_with_failure(end, checkpoint, NO_FILE_MESSAGE);
  wrong_count += (chdir("..") != 0);
  wrong_count += (rmdir(OTHER_FOLDER) != 0);
  return test_files_report(end->subject, wrong_count, end->text, "a program that has changed its folder, and the file stays");
}

/**
 * Go on with a run whose path is a symbolic link to its file, and add its first parts.
 *
 * @param size_t part_count
 *   How many.
 *
 * @return struct checkpoint*
 *   The open file, which the caller closes; NULL on failure.
 */
static struct checkpoint* resume_through_link(size_t part_count) {
  int wrong_count = test_files_write(SHORT_LINE);
  wrong_count += (rename(TEST_PATH, MOVED_PATH) != 0);
  wrong_count += (symlink(MOVED_PATH, TEST_PATH) != 0);
  struct checkpoint *checkpoint = test_run_resume_short();
  wrong_count += add_parts(checkpoint, part_count);
  if (wrong_count != 0) {
    printf("%d things were wrong with the run through a link.\n", wrong_count);
  }
  return checkpoint;
}

/**
 * End a run that has its file through a symbolic link. When the end deletes something, it is
 * the link, and the file behind it stays.
 *
 * @param const struct run_end *end
 *   How the run ends.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_link(const struct run_end *end) {
  struct checkpoint *checkpoint = resume_through_link(end->part_count);
  int wrong_count = (checkpoint == NULL);
  wrong_count += end->end_run(checkpoint);
  wrong_count += !test_files_hold(MOVED_PATH, end->text);
  int failure_count = test_files_report(end->subject, wrong_count, end->kept_text, "a link to the file: what stands behind it stays");
  int unlink_status = unlink(MOVED_PATH);
  test_files_clear(); // The next test would write through a link that is left.
  return failure_count + (unlink_status != 0);
}

/**
 * End a run through a symbolic link after somebody has deleted the file behind it. The link
 * stays, because it doesn't lead to the run's file any more.
 *
 * @param const struct run_end *end
 *   How the run ends.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_link_to_deleted_file(const struct run_end *end) {
  struct checkpoint *checkpoint = resume_through_link(end->part_count);
  int wrong_count = (unlink(MOVED_PATH) != 0);
  wrong_count += end_with_failure(end, checkpoint, NO_FILE_MESSAGE);
  wrong_count += (unlink(TEST_PATH) != 0);
  return test_files_report(end->subject, wrong_count, NULL, "a link whose file somebody has deleted stays");
}

/**
 * End a run while the system doesn't let its file be deleted.
 *
 * @param const struct run_end *end
 *   How the run ends. That deletes the file.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_failed_delete(const struct run_end *end) {
  struct checkpoint *checkpoint = test_run_start_short();
  int wrong_count = add_parts(checkpoint, end->part_count);
  planned_calls_start((struct call_plan){.delete_error = EACCES});
  wrong_count += end_with_failure(end, checkpoint, MESSAGE_START "cannot delete '" TEST_PATH "': Permission denied.\n");
  (void)planned_calls_stop(); // The message says that the plan was followed.
  return test_files_report(end->subject, wrong_count, end->text, "a file that can't be deleted");
}

/**
 * End a run in each way, whatever has become of the file at its path.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_paths_at_the_end(void) {
  static const struct run_end ends[] = {
    {"checkpoint_finish()", checkpoint_finish, SHORT_PART_COUNT, COMPLETE_TEXT, NULL},
    {"checkpoint_close() without a part", checkpoint_close, 0, SHORT_LINE, NULL},
    {"checkpoint_close() with a part", checkpoint_close, 1, SHORT_LINE "0,a\n", SHORT_LINE "0,a\n"},
  };
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(ends) / sizeof(ends[0]); i++) {
    failure_count += check_deleted_file(&ends[i]);
    failure_count += check_other_file(&ends[i]);
    failure_count += check_moved_file(&ends[i]);
    failure_count += check_changed_folder(&ends[i]);
    failure_count += check_link(&ends[i]);
    failure_count += check_link_to_deleted_file(&ends[i]);
  }
  failure_count += check_failed_delete(&ends[0]);
  return failure_count + check_failed_delete(&ends[1]);
}

/** {@inheritdoc} */
int run_end_unit_tests(void) {
  int failure_count = check_parts_of_new_run();
  failure_count += check_parts_of_old_run();
  failure_count += check_incomplete_run();
  failure_count += check_run_without_last_part();
  failure_count += check_complete_run();
  failure_count += check_new_run_without_part();
  failure_count += check_old_run_without_part();
  failure_count += check_paths_at_the_end();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
