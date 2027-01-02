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
 * @file start_unit_tests.c
 * @brief Tests how a run starts, and what becomes of what stands at its paths.
 */

/**
 * For alarm() and the functions for links, pipes and permissions, which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include <test.h>
#include <test_files.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "planned_calls.h"
#include "start_unit_tests.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * An earlier file with parts.
 */
#define EARLIER_TEXT SHORT_LINE "1,a\n2,b\n"

/**
 * A file that belongs to somebody else, and what it holds.
 */
#define LETTER_PATH "letter.txt"
#define LETTER_TEXT "Dear friend\n"

/**
 * The refusals of a start: a file is there, and the unfinished name is no file.
 */
static const struct expected_error already_there = {CHECKPOINT_ALREADY_THERE, CHECKPOINT_STEP_CHECK, 0, 0, "'" TEST_PATH "' is there already. checkpoint_resume() goes on with it, and checkpoint_overwrite() replaces it."};
static const struct expected_error no_draft = {CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_START, 0, EINVAL, "cannot start the '.unfinished' file of '" TEST_PATH "': The path leads to something else than a file."};

/**
 * After how many seconds a call that waits ends the tests.
 */
#define WAIT_LIMIT 10

/**
 * Start a run where there is a file already: checkpoint_create() refuses it, also an empty one.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_earlier_file(void) {
  static const char *const texts[] = {EARLIER_TEXT, ""};
  static const char *const names[] = {"a file that is there stays", "an empty file that is there stays"};
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(texts) / sizeof(texts[0]); i++) {
    size_t wrong_count = checked_files_write(texts[i]);
    struct checkpoint_error error = test_errors_spoil();
    wrong_count += (checkpoint_create(&short_run, &error) != NULL);
    wrong_count += !test_errors_has(&error, TEST_PATH, &already_there);
    failure_count += checked_files_report("checkpoint_create()", wrong_count, texts[i], names[i]);
  }
  return failure_count;
}

/**
 * Start a run with checkpoint_overwrite(), and add a part. A part 1 of an earlier file is gone.
 *
 * @param const char *earlier_text
 *   What the earlier file holds; NULL when there is none.
 * @param const char *name
 *   Which check it is.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_overwrite(const char *earlier_text, const char *name) {
  static const char *const cells[] = {"c"};
  checked_files_clear();
  size_t wrong_count = (earlier_text == NULL) ? 0 : checked_files_write(earlier_text);
  planned_calls_start((struct call_plan){.lock_error = 0});
  struct checkpoint_error error = test_errors_spoil();
  struct checkpoint *checkpoint = checkpoint_overwrite(&short_run, &error);
  wrong_count += !test_errors_is_clear(&error);
  struct call_report report = planned_calls_stop();
  wrong_count += report.unsynced_count != 0 || report.unlocked_count != 0;
  wrong_count += (checkpoint_add(checkpoint, 1, cells, 1, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_overwrite()", wrong_count, SHORT_LINE "1,c\n", name);
}

/**
 * Start a run: its first lines have to be on the disk before the file gets its name. Otherwise
 * a power failure could leave an empty file, which no run can go on with.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_disk_before_name(void) {
  planned_calls_start((struct call_plan){.lock_error = 0});
  struct checkpoint *checkpoint = test_run_start_short();
  struct call_report report = planned_calls_stop();
  size_t wrong_count = checkpoint == NULL || report.unsynced_count != 0;
  size_t failure_count = checked_files_report("checkpoint_create()", wrong_count, SHORT_LINE, "the file is on the disk before it gets its name");
  enum checkpoint_status close_status = checkpoint_close(&checkpoint, NULL);
  return failure_count + unit_test_report("checkpoint_close()", "the file that was on the disk before its name", close_status == CHECKPOINT_OK);
}

/**
 * Write somebody else's file, and a link to it, where the run finds no other file.
 *
 * @param const char *link_path
 *   The path of the link.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t link_letter(const char *link_path) {
  checked_files_clear();
  size_t write_status = unit_test_write_text(LETTER_PATH, LETTER_TEXT);
  int link_status = symlink(LETTER_PATH, link_path);
  return write_status + (link_status != 0);
}

/**
 * Start runs where the path is a link to somebody else's file. The link can be replaced, and
 * the file behind it has to stay.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_link_at_the_path(void) {
  size_t wrong_count = link_letter(TEST_PATH);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_create(&short_run, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &already_there);
  size_t failure_count = checked_files_report("checkpoint_create()", wrong_count, LETTER_TEXT, "a link to a file stays");

  struct checkpoint *checkpoint = checkpoint_overwrite(&short_run, NULL);
  wrong_count = (checkpoint == NULL);
  wrong_count += !checked_files_hold(LETTER_PATH, LETTER_TEXT);
  failure_count += checked_files_report("checkpoint_overwrite()", wrong_count, SHORT_LINE, "it replaces a link, and not the file behind it");
  wrong_count = (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  wrong_count += (unlink(LETTER_PATH) != 0);
  return failure_count + checked_files_report("checkpoint_close()", wrong_count, NULL, "it deletes the file, and not the letter");
}

/**
 * Start a run where the path is a link that leads to no file.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_link_to_nothing(void) {
  checked_files_clear();
  size_t wrong_count = (symlink("no-such-file.txt", TEST_PATH) != 0);
  struct checkpoint *checkpoint = checkpoint_create(&short_run, NULL);
  struct stat information = {.st_mode = 0};
  wrong_count += lstat(TEST_PATH, &information) != 0 || S_ISREG(information.st_mode) == 0;
  size_t failure_count = checked_files_report("checkpoint_create()", wrong_count, SHORT_LINE, "a link that leads to no file is replaced");
  enum checkpoint_status close_status = checkpoint_close(&checkpoint, NULL);
  return failure_count + unit_test_report("checkpoint_close()", "the file in the place of a link to nothing", close_status == CHECKPOINT_OK);
}

/**
 * Start a run where the unfinished name is a link to somebody else's file.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_link_at_the_unfinished_name(void) {
  static const struct expected_error link_there = {CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_START, 0, ELOOP, "cannot start the '.unfinished' file of '" TEST_PATH "': Too many levels of symbolic links."};
  size_t wrong_count = link_letter(TEST_NEW_PATH);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_create(&short_run, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &link_there);
  wrong_count += !checked_files_hold(LETTER_PATH, LETTER_TEXT);
  wrong_count += (unlink(LETTER_PATH) != 0);
  wrong_count += (unlink(TEST_NEW_PATH) != 0);
  return checked_files_report("checkpoint_create()", wrong_count, NULL, "nothing is written behind a link at the unfinished name");
}

/**
 * Replace a file that only its owner may read. Nobody else may read the new one either.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_permissions(void) {
  size_t wrong_count = checked_files_write(EARLIER_TEXT);
  wrong_count += (chmod(TEST_PATH, S_IRUSR | S_IWUSR) != 0);
  struct checkpoint *checkpoint = checkpoint_overwrite(&short_run, NULL);
  struct stat information = {.st_mode = 0};
  wrong_count += (stat(TEST_PATH, &information) != 0);
  wrong_count += ((information.st_mode & (S_IRWXU | S_IRWXG | S_IRWXO)) != (S_IRUSR | S_IWUSR));
  size_t failure_count = checked_files_report("checkpoint_overwrite()", wrong_count, SHORT_LINE, "the new file has the permissions of the earlier one");
  enum checkpoint_status close_status = checkpoint_close(&checkpoint, NULL);
  return failure_count + unit_test_report("checkpoint_close()", "the file with the permissions of the earlier one", close_status == CHECKPOINT_OK);
}

/**
 * Tell whether a pipe is still there, and take it away.
 *
 * @param const char *path
 *   Its path.
 *
 * @return size_t
 *   0 when it was; otherwise 1.
 */
static size_t remove_pipe(const char *path) {
  struct stat information = {.st_mode = 0};
  int status = lstat(path, &information);
  bool is_pipe = status == 0 && S_ISFIFO(information.st_mode);
  int unlink_status = unlink(path);
  return (is_pipe && unlink_status == 0) ? 0 : 1;
}

/**
 * Call each function that opens a file with something at its path that is no file. Each one
 * refuses it.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t refuse_other_kind(void) {
  static const struct expected_error no_file = {CHECKPOINT_READ_FAILED, CHECKPOINT_STEP_OPEN, 0, EINVAL, "cannot open '" TEST_PATH "': The path leads to something else than a file."};
  struct checkpoint_error error = test_errors_spoil();
  size_t count = 99;
  size_t wrong_count = checkpoint_count(TEST_PATH, &count, &error) != CHECKPOINT_COUNT_FAILED || count != SIZE_MAX;
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_file);
  error = test_errors_spoil();
  wrong_count += (test_run_resume_short(&error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_file);
  error = test_errors_spoil();
  wrong_count += (checkpoint_create(&short_run, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_draft);
  error = test_errors_spoil();
  wrong_count += (checkpoint_overwrite(&short_run, &error) != NULL);
  return wrong_count + !test_errors_has(&error, TEST_PATH, &no_draft);
}

/**
 * Call each function that opens a file with a pipe that nobody has open. None may wait for its
 * other end, and the pipe stays.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_pipe_at_the_path(void) {
  checked_files_clear();
  size_t wrong_count = (mkfifo(TEST_PATH, S_IRUSR | S_IWUSR) != 0);
  (void)alarm(WAIT_LIMIT); // It ends the tests when a call waits.
  wrong_count += refuse_other_kind();
  (void)alarm(0); // Nothing waits any more.
  wrong_count += remove_pipe(TEST_PATH);
  return checked_files_report("four functions", wrong_count, NULL, "a pipe in the place of the file is refused at once, and stays");
}

/**
 * Call each function that opens a file with a link to a device that reads as an empty file.
 * Nobody could go on with what is written there.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_device_at_the_path(void) {
  checked_files_clear();
  size_t wrong_count = (symlink("/dev/null", TEST_PATH) != 0);
  wrong_count += refuse_other_kind();
  wrong_count += (unlink(TEST_PATH) != 0);
  return checked_files_report("four functions", wrong_count, NULL, "a link to a device is refused, and stays");
}

/**
 * Start a run where the unfinished name is a pipe.
 *
 * @param bool is_read
 *   Whether somebody reads the pipe.
 * @param const char *name
 *   The name of the check.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_pipe_at_the_unfinished_name(bool is_read, const char *name) {
  checked_files_clear();
  size_t wrong_count = (mkfifo(TEST_NEW_PATH, S_IRUSR | S_IWUSR) != 0);
  int reading_end = is_read ? open(TEST_NEW_PATH, O_RDONLY | O_NONBLOCK) : -1;
  struct checkpoint_error error = test_errors_spoil();
  (void)alarm(WAIT_LIMIT); // As above.
  wrong_count += (checkpoint_create(&short_run, &error) != NULL);
  (void)alarm(0); // As above.
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_draft);
  if (is_read) {
    wrong_count += (close(reading_end) != 0);
  }
  wrong_count += remove_pipe(TEST_NEW_PATH);
  return checked_files_report("checkpoint_create()", wrong_count, NULL, name);
}

/**
 * Start a run in a folder that isn't there.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_missing_folder(void) {
  static const struct expected_error no_folder = {CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_START, 0, ENOENT, "cannot start the '.unfinished' file of 'no-such-folder/run.txt': No such file or directory."};
  struct checkpoint_run lost_run = short_run;
  lost_run.path = "no-such-folder/run.txt";
  struct checkpoint_error error = test_errors_spoil();
  size_t wrong_count = (checkpoint_create(&lost_run, &error) != NULL);
  wrong_count += !test_errors_has(&error, lost_run.path, &no_folder);

  // Without the path, the sentence names the file in another way.
  static const struct expected_error unnamed_file = {CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_START, 0, ENOENT, "cannot start the '.unfinished' file of the file: No such file or directory."};
  wrong_count += !test_errors_has(&error, NULL, &unnamed_file);
  return unit_test_report("checkpoint_create()", "a folder that isn't there", wrong_count == 0);
}

/** {@inheritdoc} */
size_t run_start_unit_tests(void) {
  size_t failure_count = check_earlier_file();
  failure_count += check_overwrite(EARLIER_TEXT, "it replaces an earlier file");
  failure_count += check_overwrite(NULL, "it needs no earlier file");
  failure_count += check_disk_before_name();
  failure_count += check_link_at_the_path();
  failure_count += check_link_to_nothing();
  failure_count += check_link_at_the_unfinished_name();
  failure_count += check_permissions();
  failure_count += check_pipe_at_the_path();
  failure_count += check_device_at_the_path();
  failure_count += check_pipe_at_the_unfinished_name(false, "a pipe with the unfinished name that nobody reads is refused at once, and stays");
  failure_count += check_pipe_at_the_unfinished_name(true, "a pipe with the unfinished name that somebody reads stays too");
  failure_count += check_missing_folder();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
