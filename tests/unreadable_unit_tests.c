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
 * @file unreadable_unit_tests.c
 * @brief Tests what stands at the path and can't be read as a file of a run.
 */

/**
 * For chmod(), geteuid(), mkdir() and rmdir(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <test.h>
#include <test_files.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "planned_calls.h"
#include "test_errors.h"
#include "test_run.h"
#include "unreadable_unit_tests.h"

/**
 * Ask for the parts of the run's file, and try to go on with it. Both have to fail for the same
 * reason, and no part comes.
 *
 * @param const struct expected_error *expected
 *   The refusal.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t refuse_file(const struct expected_error *expected) {
  struct taken_parts parts = {.count = 0};
  struct checkpoint_error error = test_errors_spoil();
  size_t count = 99;
  size_t wrong_count = checkpoint_count(TEST_PATH, &count, &error) != CHECKPOINT_COUNT_FAILED || count != SIZE_MAX;
  wrong_count += !test_errors_has(&error, TEST_PATH, expected);
  error = test_errors_spoil();
  wrong_count += (test_run_resume_wide(&parts, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, expected);
  return wrong_count + (parts.count != 0);
}

/**
 * Check a file with something behind a zero byte, which would hide it: no stop leaves that.
 *
 * @param const char *bytes
 *   The bytes of the file.
 * @param size_t length
 *   How many there are.
 * @param const char *name
 *   What stands behind the zero byte.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_zero_byte(const char *bytes, size_t length, const char *name) {
  static const struct expected_error zero_byte = {CHECKPOINT_WRONG_FORM, CHECKPOINT_STEP_CHECK, 0, 0, "'" TEST_PATH "' isn't the file of a run: it has a zero byte."};
  size_t wrong_count = unit_test_write_bytes(TEST_PATH, bytes, length);
  wrong_count += refuse_file(&zero_byte);
  wrong_count += !checked_files_are_bytes(bytes, length);
  return unit_test_report("checkpoint_count() and checkpoint_resume()", name, wrong_count == 0);
}

/**
 * Check the zero bytes that no stop leaves.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_zero_bytes(void) {
  static const char part_behind[] = WIDE_LINES "0,a,1\n\0001,a,1\n";
  static const char piece_behind[] = WIDE_LINES "0,a,1\n1,\0a";
  static const char zeros_behind[] = WIDE_LINES "0,a,1\n1,\0a\0\0";
  size_t failure_count = check_zero_byte(part_behind, sizeof(part_behind) - 1, "a zero byte in front of a part");
  failure_count += check_zero_byte(piece_behind, sizeof(piece_behind) - 1, "a zero byte in the piece that was cut off");
  return failure_count + check_zero_byte(zeros_behind, sizeof(zeros_behind) - 1, "a zero byte in the piece, and zeros at the end");
}

/**
 * Look for a file where there is none, and try to go on with it.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_missing_file(void) {
  static const struct expected_error no_file = {CHECKPOINT_MISSING, CHECKPOINT_STEP_OPEN, 0, ENOENT, "cannot open '" TEST_PATH "': No such file or directory."};
  struct taken_parts parts = {.count = 0};
  struct checkpoint_error error = test_errors_spoil();
  size_t count = 99;
  checked_files_clear();
  size_t wrong_count = checkpoint_count(TEST_PATH, &count, &error) != CHECKPOINT_NO_FILE || count != 0;
  wrong_count += !test_errors_is_clear(&error);
  error = test_errors_spoil();
  wrong_count += (test_run_resume_wide(&parts, &error) != NULL);
  wrong_count += parts.count != 0 || !test_errors_has(&error, TEST_PATH, &no_file);
  return checked_files_report("checkpoint_count() and checkpoint_resume()", wrong_count, NULL, "no file");
}

/**
 * Check a folder in the place of the file. A new file can't take its place either, and nothing
 * is left of it.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_folder_at_the_path(void) {
  static const struct expected_error no_file = {CHECKPOINT_READ_FAILED, CHECKPOINT_STEP_OPEN, 0, EISDIR, "cannot open '" TEST_PATH "': Is a directory."};
  static const struct expected_error no_draft = {CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_START, 0, EISDIR, "cannot start the '.unfinished' file of '" TEST_PATH "': Is a directory."};
  checked_files_clear();
  size_t wrong_count = (mkdir(TEST_PATH, 0777) != 0);
  wrong_count += refuse_file(&no_file);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_create(&wide_run, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_draft);
  wrong_count += (rmdir(TEST_PATH) != 0);
  return checked_files_report("three functions", wrong_count, NULL, "a folder in the place of the file, and nothing is left");
}

/**
 * Open a file that may be read and not written. Who asks for its parts learns that at once.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_unwritable_file(void) {
  static const struct expected_error no_right = {CHECKPOINT_READ_FAILED, CHECKPOINT_STEP_OPEN, 0, EACCES, "cannot open '" TEST_PATH "': Permission denied."};

  // The administrator may write everywhere.
  uid_t user = geteuid();
  if (user == 0) {
    return unit_test_report("a file that may not be written", "a check is skipped, because no file is closed for the administrator", true);
  }
  size_t wrong_count = checked_files_write(WIDE_LINES THREE_PARTS);
  wrong_count += (chmod(TEST_PATH, S_IRUSR) != 0);
  wrong_count += refuse_file(&no_right);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_create(&wide_run, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_right);
  error = test_errors_spoil();
  wrong_count += (checkpoint_overwrite(&wide_run, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_right);
  wrong_count += (chmod(TEST_PATH, S_IRUSR | S_IWUSR) != 0);
  return checked_files_report("four functions", wrong_count, WIDE_LINES THREE_PARTS, "a file that may not be written");
}

/**
 * Count the parts of a device that gives zero bytes without an end. It is refused, and not read
 * until the memory is gone.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_endless_device(void) {
  static const struct expected_error no_file = {CHECKPOINT_READ_FAILED, CHECKPOINT_STEP_OPEN, 0, EINVAL, "cannot open '/dev/zero': The path leads to something else than a file."};
  struct checkpoint_error error = test_errors_spoil();
  size_t count = 99;
  size_t wrong_count = checkpoint_count("/dev/zero", &count, &error) != CHECKPOINT_COUNT_FAILED || count != SIZE_MAX;
  wrong_count += !test_errors_has(&error, "/dev/zero", &no_file);
  return unit_test_report("checkpoint_count()", "a device without an end", wrong_count == 0);
}

/**
 * Read a file while the disk fails.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_failed_read(void) {
  static const struct expected_error broken_disk = {CHECKPOINT_READ_FAILED, CHECKPOINT_STEP_READ, 0, EIO, "cannot read '" TEST_PATH "': Input/output error."};
  size_t wrong_count = checked_files_write(WIDE_LINES THREE_PARTS);
  planned_calls_start((struct call_plan){.read_error = EIO});
  wrong_count += refuse_file(&broken_disk);
  struct call_report report = planned_calls_stop();
  wrong_count += report.plain_count != 1 || report.lock_count != 1;
  return checked_files_report("checkpoint_count() and checkpoint_resume()", wrong_count, WIDE_LINES THREE_PARTS, "a file that the disk can't read");
}

/** {@inheritdoc} */
size_t run_unreadable_unit_tests(void) {
  size_t failure_count = check_missing_file();
  failure_count += check_folder_at_the_path();
  failure_count += check_unwritable_file();
  failure_count += check_zero_bytes();
  failure_count += check_endless_device();
  failure_count += check_failed_read();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
