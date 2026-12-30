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
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "kept_messages.h"
#include "planned_calls.h"
#include "test_files.h"
#include "test_run.h"
#include "unreadable_unit_tests.h"

/**
 * The room for the messages of a check.
 */
#define MESSAGES_SIZE 1024

/**
 * Ask for the parts of the run's file, and try to go on with it. Both have to fail, and no
 * part comes.
 *
 * @param enum checkpoint_status expected_status
 *   What checkpoint_count() has to give.
 *
 * @return int
 *   How many things were wrong.
 */
static int refuse_file(enum checkpoint_status expected_status) {
  struct taken_parts parts = {.count = 0};
  size_t count = 99;
  int wrong_count = (checkpoint_count(TEST_PATH, &count) != expected_status);
  wrong_count += (count != 0);
  wrong_count += (test_run_resume_wide(&parts) != NULL);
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
 * @return int
 *   The number of failed checks.
 */
static int check_zero_byte(const char *bytes, size_t length, const char *name) {
  static const char *const reasons[] = {
    "'" TEST_PATH "' isn't the file of a run: it has a zero byte.",
    "'" TEST_PATH "' isn't the file of a run: it has a zero byte.",
  };
  int wrong_count = unit_test_write_file(TEST_PATH, bytes, length);
  wrong_count += kept_messages_start();
  wrong_count += refuse_file(CHECKPOINT_FAILURE);
  wrong_count += !kept_messages_are_reasons(reasons, 2);
  wrong_count += !test_files_are_bytes(bytes, length);
  return unit_test_report("checkpoint_count() and checkpoint_resume()", wrong_count == 0, name);
}

/**
 * Check the zero bytes that no stop leaves.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_zero_bytes(void) {
  static const char part_behind[] = WIDE_LINES "0,a,1\n\0001,a,1\n";
  static const char piece_behind[] = WIDE_LINES "0,a,1\n1,\0a";
  static const char zeros_behind[] = WIDE_LINES "0,a,1\n1,\0a\0\0";
  int failure_count = check_zero_byte(part_behind, sizeof(part_behind) - 1, "a zero byte in front of a part");
  failure_count += check_zero_byte(piece_behind, sizeof(piece_behind) - 1, "a zero byte in the piece that was cut off");
  return failure_count + check_zero_byte(zeros_behind, sizeof(zeros_behind) - 1, "a zero byte in the piece, and zeros at the end");
}

/**
 * Look for a file where there is none.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_missing_file(void) {
  test_files_clear();
  int wrong_count = kept_messages_start();
  wrong_count += refuse_file(CHECKPOINT_NONE);
  wrong_count += !kept_messages_are(MESSAGE_START "cannot open '" TEST_PATH "': No such file or directory.\n");
  return test_files_report("checkpoint_count() and checkpoint_resume()", wrong_count, NULL, "no file");
}

/**
 * Check a folder in the place of the file. A new file can't take its place either, and nothing
 * is left of it.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_folder_at_the_path(void) {
  static const char *const reasons[] = {
    "cannot open '" TEST_PATH "': Is a directory.",
    "cannot open '" TEST_PATH "': Is a directory.",
    "cannot start the '.unfinished' file of '" TEST_PATH "': Is a directory.",
  };
  test_files_clear();
  int wrong_count = mkdir(TEST_PATH, 0777);
  wrong_count += kept_messages_start();
  wrong_count += refuse_file(CHECKPOINT_FAILURE);
  wrong_count += (checkpoint_create(&wide_run) != NULL);
  wrong_count += !kept_messages_are_reasons(reasons, 3);
  wrong_count += (rmdir(TEST_PATH) != 0);
  return test_files_report("three functions", wrong_count, NULL, "a folder in the place of the file, and nothing is left");
}

/**
 * Open a file that may be read and not written. Who asks for its parts learns that at once.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_unwritable_file(void) {
  static const char message[] = MESSAGE_START "cannot open '" TEST_PATH "': Permission denied.\n";

  // The administrator may write everywhere.
  uid_t user = geteuid();
  if (user == 0) {
    return unit_test_report("a file that may not be written", 1, "a check is skipped, because no file is closed for the administrator");
  }
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), "%s%s%s%s", message, message, message, message);
  int wrong_count = test_files_write(WIDE_LINES THREE_PARTS);
  wrong_count += (chmod(TEST_PATH, S_IRUSR) != 0);
  wrong_count += kept_messages_start();
  wrong_count += refuse_file(CHECKPOINT_FAILURE);
  wrong_count += (checkpoint_create(&wide_run) != NULL);
  wrong_count += (checkpoint_overwrite(&wide_run) != NULL);
  wrong_count += !kept_messages_are(expected);
  wrong_count += (chmod(TEST_PATH, S_IRUSR | S_IWUSR) != 0);
  return test_files_report("four functions", wrong_count, WIDE_LINES THREE_PARTS, "a file that may not be written");
}

/**
 * Count the parts of a device that gives zero bytes without an end. It is refused, and not read
 * until the memory is gone.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_endless_device(void) {
  size_t count = 99;
  int wrong_count = kept_messages_start();
  wrong_count += (checkpoint_count("/dev/zero", &count) != CHECKPOINT_FAILURE);
  wrong_count += (count != 0);
  wrong_count += !kept_messages_are(MESSAGE_START "cannot read '/dev/zero': File too large.\n");
  return unit_test_report("checkpoint_count()", wrong_count == 0, "a device without an end");
}

/**
 * Read a file whose stream can't go to the end or back.
 *
 * @param size_t seek_number
 *   The call of fseek() that fails.
 * @param const char *name
 *   Which way it is.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_failed_seek(size_t seek_number, const char *name) {
  size_t count = 99;
  int wrong_count = test_files_write(WIDE_LINES THREE_PARTS);
  planned_calls_start((struct call_plan){.seek_number = seek_number, .seek_error = EIO});
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_count(TEST_PATH, &count) != CHECKPOINT_FAILURE);
  wrong_count += (count != 0);
  wrong_count += !kept_messages_are(MESSAGE_START "cannot read '" TEST_PATH "': Input/output error.\n");
  (void)planned_calls_stop(); // The message says that the plan was followed.
  return test_files_report("checkpoint_count()", wrong_count, WIDE_LINES THREE_PARTS, name);
}

/** {@inheritdoc} */
int run_unreadable_unit_tests(void) {
  int failure_count = check_missing_file();
  failure_count += check_folder_at_the_path();
  failure_count += check_unwritable_file();
  failure_count += check_zero_bytes();
  failure_count += check_endless_device();
  failure_count += check_failed_seek(2, "a file whose length can't be found out");
  failure_count += check_failed_seek(3, "a file that can't be read from its beginning");
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
