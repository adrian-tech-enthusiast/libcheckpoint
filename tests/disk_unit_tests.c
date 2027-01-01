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
 * @file disk_unit_tests.c
 * @brief Tests what happens when a file can't be written, cut or closed.
 */

/**
 * For close(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <stddef.h>
#include <errno.h>
#include <stdbool.h>
#include <unistd.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "disk_unit_tests.h"
#include "planned_calls.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * The refusal of a write on a full disk.
 */
static const struct expected_error full_disk = {CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_WRITE, 0, ENOSPC, "cannot write '" TEST_PATH "': No space left on device."};

/**
 * The refusal of a write, or of a cut, that the disk can't do.
 */
static const struct expected_error broken_disk = {CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_WRITE, 0, EIO, "cannot write '" TEST_PATH "': Input/output error."};

/**
 * A file with three parts whose fourth one was cut off.
 */
#define CUT_TEXT WIDE_LINES THREE_PARTS "1,0.0031"

/**
 * The cells of a part that is added.
 */
static const char *const test_cells[] = {"a", "1"};

/**
 * Let the disk be full for the unfinished file, while a run looks at the earlier one: an
 * other_program_function.
 *
 * @return size_t
 *   0 on success; otherwise 1.
 */
static size_t fill_disk_of_new_file(void) {
  struct full_disk disk;
  size_t fill_status = checked_files_fill_disk(&disk, TEST_NEW_PATH);

  // The library closes the first descriptor, and nobody needs the second one.
  return (fill_status == 0 && close(disk.kept_descriptor) == 0) ? 0 : 1;
}

/**
 * Replace a file while the disk is full.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *name
 *   Which check it is.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_full_disk_at_the_start(const struct checkpoint_run *run, const char *name) {
  size_t wrong_count = checked_files_write(WIDE_LINES THREE_PARTS);
  planned_calls_start((struct call_plan){.lock_program = fill_disk_of_new_file});
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_overwrite(run, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &full_disk);
  struct call_report report = planned_calls_stop();
  wrong_count += report.lock_count != 1 || report.wrong_count != 0;
  return checked_files_report("checkpoint_overwrite()", wrong_count, WIDE_LINES THREE_PARTS, name);
}

/**
 * Replace a file while the disk is full, with first lines that fit into the buffer of the
 * stream, and with longer ones: the disk is full before the last of these is written.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_full_disks_at_the_start(void) {
  size_t failure_count = check_full_disk_at_the_start(&wide_run, "a full disk leaves the earlier file");
  const struct checkpoint_value long_value = {"text", test_run_long_cell()};
  struct checkpoint_run long_run = wide_run;
  long_run.values = &long_value;
  long_run.value_count = 1;
  return failure_count + check_full_disk_at_the_start(&long_run, "a full disk in the middle of a value");
}

/**
 * Check a disk that becomes full between two parts. No later part is written, also when there is
 * room again: it could stand behind a piece of a line. Each later call gives the first reason once
 * more. A wrong part is still refused.
 *
 * @param const char *second_cell
 *   A cell of the part that the disk has no room for.
 * @param const char *name
 *   Which part it is.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_disk_that_fills(const char *second_cell, const char *name) {
  static const struct expected_error added_twice = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "a part was added for the second time."};
  const char *const full_cells[] = {"a", second_cell};
  struct full_disk disk;
  struct checkpoint *checkpoint = test_run_start_wide();
  struct checkpoint_error error = test_errors_spoil();
  size_t wrong_count = (checkpoint_add(checkpoint, 1, test_cells, 2, &error) != CHECKPOINT_OK);
  wrong_count += !test_errors_is_clear(&error);
  wrong_count += checked_files_fill_disk(&disk, TEST_PATH);
  error = test_errors_spoil();
  wrong_count += (checkpoint_add(checkpoint, 2, full_cells, 2, &error) != CHECKPOINT_WRITE_FAILED);
  wrong_count += !test_errors_has(&error, TEST_PATH, &full_disk);
  checked_files_empty_disk(&disk);
  error = test_errors_spoil();
  wrong_count += (checkpoint_add(checkpoint, 3, test_cells, 2, &error) != CHECKPOINT_WRITE_FAILED);
  wrong_count += !test_errors_has(&error, TEST_PATH, &full_disk);
  wrong_count += !checkpoint_has_part(checkpoint, 2) || !checkpoint_has_part(checkpoint, 3);
  error = test_errors_spoil();
  wrong_count += (checkpoint_add(checkpoint, 2, test_cells, 2, &error) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += !test_errors_has(&error, TEST_PATH, &added_twice);

  // Whoever asks only at the end has to learn it too.
  error = test_errors_spoil();
  wrong_count += (checkpoint_close(&checkpoint, &error) != CHECKPOINT_WRITE_FAILED);
  wrong_count += !test_errors_has(&error, TEST_PATH, &full_disk);
  return checked_files_report("checkpoint_add()", wrong_count, WIDE_LINES "1,a,1\n", name);
}

/**
 * Calculate a run while the disk is full from its first part on.
 *
 * @param const char *subject
 *   The function that ends the run.
 * @param end_run_function end_run
 *   The same.
 * @param const struct expected_error *expected
 *   What it has to refuse, or NULL when it ends the run well.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_disk_without_room(const char *subject, end_run_function end_run, const struct expected_error *expected) {
  struct full_disk disk;
  struct checkpoint *checkpoint = test_run_start_short();
  size_t wrong_count = checked_files_fill_disk(&disk, TEST_PATH);
  for (size_t part = 0; part < SHORT_PART_COUNT; part++) {
    struct checkpoint_error part_error = test_errors_spoil();
    wrong_count += (checkpoint_add(checkpoint, part, test_cells, 1, &part_error) != CHECKPOINT_WRITE_FAILED);
    wrong_count += !test_errors_has(&part_error, TEST_PATH, &full_disk);
    wrong_count += !checkpoint_has_part(checkpoint, part);
  }
  checked_files_empty_disk(&disk);
  struct checkpoint_error error = test_errors_spoil();
  enum checkpoint_status status = end_run(&checkpoint, &error);
  enum checkpoint_status expected_status = (expected == NULL) ? CHECKPOINT_OK : expected->status;
  bool is_right = (expected == NULL) ? test_errors_is_clear(&error) : test_errors_has(&error, TEST_PATH, expected);
  wrong_count += status != expected_status || !is_right;
  return checked_files_report(subject, wrong_count, NULL, "a disk that is full from the first part on: one reason for each part, and no file is left");
}

/**
 * Check a disk that is full when a run goes on: the run begins, its next part can't be
 * written, and the file has every complete line.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_full_disk_later(void) {
  struct full_disk disk;
  struct taken_parts parts = {.count = 0};
  size_t wrong_count = checked_files_write(CUT_TEXT);
  struct checkpoint *checkpoint = test_run_resume_wide(&parts, NULL);
  wrong_count += (parts.count != 3);
  wrong_count += checked_files_fill_disk(&disk, TEST_PATH);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_add(checkpoint, 1, test_cells, 2, &error) != CHECKPOINT_WRITE_FAILED);
  wrong_count += !test_errors_has(&error, TEST_PATH, &full_disk);
  checked_files_empty_disk(&disk);
  error = test_errors_spoil();
  wrong_count += (checkpoint_close(&checkpoint, &error) != CHECKPOINT_WRITE_FAILED);
  wrong_count += !test_errors_has(&error, TEST_PATH, &full_disk);
  return checked_files_report("checkpoint_resume()", wrong_count, WIDE_LINES THREE_PARTS, "a full disk doesn't keep a run from going on, and no part is lost");
}

/**
 * Check a file that can't be cut: it is refused, and nothing is lost.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_failed_cut(void) {
  struct taken_parts parts = {.count = 0};
  size_t wrong_count = checked_files_write(CUT_TEXT);
  planned_calls_start((struct call_plan){.cut_error = EIO});
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (test_run_resume_wide(&parts, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &broken_disk);
  struct call_report report = planned_calls_stop();
  wrong_count += (report.lock_count != 1);
  return checked_files_report("checkpoint_resume()", wrong_count, CUT_TEXT, "a file that can't be cut");
}

/**
 * Close a file while the system says that a write was lost.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_failed_close(void) {
  struct checkpoint *checkpoint = test_run_start_wide();
  size_t wrong_count = (checkpoint_add(checkpoint, 1, test_cells, 2, NULL) != CHECKPOINT_OK);
  planned_calls_start((struct call_plan){.close_error = EIO});
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_close(&checkpoint, &error) != CHECKPOINT_WRITE_FAILED);
  wrong_count += checkpoint != NULL || !test_errors_has(&error, TEST_PATH, &broken_disk);
  struct call_report report = planned_calls_stop();
  wrong_count += report.wrong_count;
  return checked_files_report("checkpoint_close()", wrong_count, WIDE_LINES "1,a,1\n", "a file that can't be closed");
}

/**
 * Close a file whose descriptor the program has closed by mistake. Nobody can say whether the
 * path leads to it, and this first reason is the one that the call gives.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_closed_descriptor(void) {
  static const struct expected_error no_descriptor = {CHECKPOINT_READ_FAILED, CHECKPOINT_STEP_FIND, 0, EBADF, "cannot find '" TEST_PATH "': Bad file descriptor."};
  struct full_disk disk;
  struct checkpoint *checkpoint = test_run_start_wide();
  size_t wrong_count = (checkpoint_add(checkpoint, 1, test_cells, 2, NULL) != CHECKPOINT_OK);
  wrong_count += checked_files_fill_disk(&disk, TEST_PATH);
  checked_files_empty_disk(&disk);
  wrong_count += (close(disk.descriptor) != 0);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_close(&checkpoint, &error) != CHECKPOINT_READ_FAILED);
  wrong_count += !test_errors_has(&error, TEST_PATH, &no_descriptor);
  return checked_files_report("checkpoint_close()", wrong_count, WIDE_LINES "1,a,1\n", "a file whose descriptor is closed already");
}

/** {@inheritdoc} */
size_t run_disk_unit_tests(void) {
  size_t failure_count = check_full_disks_at_the_start();
  failure_count += check_disk_that_fills("1", "a disk that fills with a short part: one reason, no part after it, and the ones from before stay");
  const char *long_cell = test_run_long_cell();
  failure_count += check_disk_that_fills(long_cell, "a disk that fills in the middle of a long part: the same");

  // The caller has all results. Only for a run that goes on, the file misses something.
  failure_count += check_disk_without_room("checkpoint_finish()", checkpoint_finish, NULL);
  failure_count += check_disk_without_room("checkpoint_close()", checkpoint_close, &full_disk);
  failure_count += check_full_disk_later();
  failure_count += check_failed_cut();
  failure_count += check_failed_close();
  failure_count += check_closed_descriptor();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
