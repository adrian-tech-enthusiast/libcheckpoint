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
 * @file part_cells_unit_tests.c
 * @brief Tests a part whose cells come one by one: texts, counts and numbers.
 */

#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <str_number.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "part_cells_unit_tests.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * The cells of each kind, and what the file holds of them.
 */
#define EACH_KIND_CELL_COUNT 9
#define EACH_KIND_LINE "2,\"a, \"\"b\"\"\",,18446744073709551615,0,0.10000000000000001,-0,4.9406564584124654e-324,-1.7976931348623157e+308,0.33333333333333331\n"

/**
 * The numbers among them, in their order.
 */
static const double numbers[] = {0.1, -0.0, DBL_TRUE_MIN, -DBL_MAX, 1.0 / 3.0};
#define NUMBER_COUNT (sizeof(numbers) / sizeof(numbers[0]))

/**
 * Where the numbers begin in the cells.
 */
#define FIRST_NUMBER_CELL (EACH_KIND_CELL_COUNT - NUMBER_COUNT)

/**
 * Compare the cells of the part with what was added: a checkpoint_take_function.
 *
 * @param size_t part
 *   The part.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 * @param void *context
 *   A size_t that counts the numbers that came back with the same bits.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when each of them is a number; otherwise CHECKPOINT_WRONG_FORM.
 */
static enum checkpoint_status count_same_numbers(size_t part, const char *const *cells, size_t cell_count, void *context) {
  size_t *same_count = context;
  if (part != 2 || cell_count != EACH_KIND_CELL_COUNT) {
    return CHECKPOINT_WRONG_FORM;
  }
  for (size_t i = 0; i < NUMBER_COUNT; i++) {
    double value = 77.0;
    if (str_parse_double(cells[FIRST_NUMBER_CELL + i], &value) != STR_OK) {
      return CHECKPOINT_WRONG_FORM;
    }

    // The sign tells the two zeros apart.
    int sign = signbit(value) ? 1 : 0;
    int expected_sign = signbit(numbers[i]) ? 1 : 0;
    bool is_same = value == numbers[i] && sign == expected_sign;
    *same_count += is_same ? 1 : 0;
  }
  return CHECKPOINT_OK;
}

/**
 * Add a part with cells of each kind, and one without cells, and read them back.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_each_kind(void) {
  struct checkpoint_run run = short_run;
  run.max_cell_count = EACH_KIND_CELL_COUNT;
  checked_files_clear();
  struct checkpoint *checkpoint = checkpoint_create(&run, NULL);
  struct checkpoint_part part = checkpoint_part_start(checkpoint, 2);
  checkpoint_part_add_text(&part, "a, \"b\"");
  checkpoint_part_add_text(&part, "");
  checkpoint_part_add_size(&part, SIZE_MAX);
  checkpoint_part_add_size(&part, 0);
  for (size_t i = 0; i < NUMBER_COUNT; i++) {
    checkpoint_part_add_double(&part, numbers[i]);
  }

  // Nothing is given before the part is finished.
  size_t wrong_count = checkpoint_has_part(checkpoint, 2) || !checked_files_are(SHORT_LINE);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_part_finish(&part, &error) != CHECKPOINT_OK);
  wrong_count += !test_errors_is_clear(&error) || !checkpoint_has_part(checkpoint, 2);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  size_t failure_count = checked_files_report("checkpoint_part_finish()", wrong_count, SHORT_LINE EACH_KIND_LINE, "cells of each kind");

  size_t same_count = 0;
  checkpoint = checkpoint_resume(&run, count_same_numbers, &same_count, NULL);
  failure_count += unit_test_report("checkpoint_part_add_double()", "each number comes back with the same bits", same_count == NUMBER_COUNT);
  part = checkpoint_part_start(checkpoint, 0);
  wrong_count = (checkpoint_part_finish(&part, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return failure_count + checked_files_report("checkpoint_part_finish()", wrong_count, SHORT_LINE EACH_KIND_LINE "0\n", "a part without cells");
}

/**
 * Collect two parts at the same time. Each one has its own cells, and the lines stand in the order
 * of the finishes.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_two_parts(void) {
  struct checkpoint *checkpoint = test_run_start_short();
  struct checkpoint_part first = checkpoint_part_start(checkpoint, 0);
  struct checkpoint_part second = checkpoint_part_start(checkpoint, 1);
  checkpoint_part_add_text(&first, "a");
  checkpoint_part_add_text(&second, "b");
  size_t wrong_count = (checkpoint_part_finish(&second, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_part_finish(&first, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_part_start()", wrong_count, SHORT_LINE "1,b\n0,a\n", "two parts at the same time");
}

/**
 * Add a cell without a text: an add_cells_function.
 *
 * @param struct checkpoint_part *part
 *   The part.
 */
static void add_missing_text(struct checkpoint_part *part) {
  checkpoint_part_add_text(part, NULL);
}

/**
 * Add a cell with a line break, and then a right one: an add_cells_function.
 *
 * @param struct checkpoint_part *part
 *   The part.
 */
static void add_line_break(struct checkpoint_part *part) {
  checkpoint_part_add_text(part, "a\nb");
  checkpoint_part_add_text(part, "c");
}

/**
 * Add a number that is none, and then a cell that is missing: an add_cells_function. The first
 * refusal is the one that the finish gives.
 *
 * @param struct checkpoint_part *part
 *   The part.
 */
static void add_no_number(struct checkpoint_part *part) {
  checkpoint_part_add_double(part, (double)NAN);
  checkpoint_part_add_text(part, NULL);
}

/**
 * Add a cell that is missing, and then an infinity: an add_cells_function.
 *
 * @param struct checkpoint_part *part
 *   The part.
 */
static void add_late_infinity(struct checkpoint_part *part) {
  checkpoint_part_add_text(part, NULL);
  checkpoint_part_add_double(part, (double)INFINITY);
}

/**
 * Add an infinity: an add_cells_function.
 *
 * @param struct checkpoint_part *part
 *   The part.
 */
static void add_infinity(struct checkpoint_part *part) {
  checkpoint_part_add_double(part, -(double)INFINITY);
}

/**
 * Add a cell more than the run allows: an add_cells_function.
 *
 * @param struct checkpoint_part *part
 *   The part.
 */
static void add_two_cells(struct checkpoint_part *part) {
  checkpoint_part_add_size(part, 1);
  checkpoint_part_add_size(part, 2);
}

/**
 * Adds cells to a part.
 */
typedef void (*add_cells_function)(struct checkpoint_part *part);

/**
 * A part that is refused.
 */
struct refused_part {

  /**
   * What is wrong with it.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * Its number.
   *
   * @var size_t number.
   */
  size_t number;

  /**
   * What adds its cells.
   *
   * @var add_cells_function add_cells.
   */
  add_cells_function add_cells;

  /**
   * The refusal.
   *
   * @var struct expected_error expected.
   */
  struct expected_error expected;
};

/**
 * Finish parts that are refused. The file stays as it is, and the part can be added again.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refused_parts(void) {
  static const struct refused_part cases[] = {
    {"a text that is missing", 1, add_missing_text, {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "a cell of a part is missing."}},
    {"a cell with a line break, and a right one behind it", 1, add_line_break, {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "a cell of a part has a line break."}},
    {"no number, and then no text", 1, add_no_number, {CHECKPOINT_NOT_FINITE, CHECKPOINT_STEP_NONE, 0, 0, "a number of a part isn't finite."}},
    {"no text, and then an infinity", 1, add_late_infinity, {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "a cell of a part is missing."}},
    {"an infinity", 1, add_infinity, {CHECKPOINT_NOT_FINITE, CHECKPOINT_STEP_NONE, 0, 0, "a number of a part isn't finite."}},
    {"a cell too many", 1, add_two_cells, {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "a part has more cells than the run allows."}},
    {"a part that the run doesn't have", SHORT_PART_COUNT, add_infinity, {CHECKPOINT_NOT_FINITE, CHECKPOINT_STEP_NONE, 0, 0, "a number of a part isn't finite."}},
  };
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    struct checkpoint *checkpoint = test_run_start_short();
    struct checkpoint_part part = checkpoint_part_start(checkpoint, cases[i].number);
    cases[i].add_cells(&part);
    struct checkpoint_error error = test_errors_spoil();
    size_t wrong_count = (checkpoint_part_finish(&part, &error) != cases[i].expected.status);
    wrong_count += !test_errors_has(&error, NULL, &cases[i].expected) || !checked_files_are(SHORT_LINE);
    part = checkpoint_part_start(checkpoint, 1);
    checkpoint_part_add_double(&part, 0.5);
    wrong_count += (checkpoint_part_finish(&part, NULL) != CHECKPOINT_OK);
    wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
    failure_count += checked_files_report("checkpoint_part_finish()", wrong_count, SHORT_LINE "1,0.5\n", cases[i].name);
  }
  return failure_count;
}

/**
 * Add a part that is given already, and one that the run doesn't have.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refused_numbers(void) {
  static const struct expected_error second_time = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "a part was added for the second time."};
  static const struct expected_error unknown_part = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "the run doesn't have the part that was added."};
  size_t wrong_count = checked_files_write(SHORT_LINE "1,a\n");
  struct checkpoint *checkpoint = test_run_resume_short(NULL);
  struct checkpoint_part part = checkpoint_part_start(checkpoint, 1);
  struct checkpoint_error error = test_errors_spoil();
  wrong_count += (checkpoint_part_finish(&part, &error) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += !test_errors_has(&error, NULL, &second_time);
  part = checkpoint_part_start(checkpoint, SHORT_PART_COUNT);
  error = test_errors_spoil();
  wrong_count += (checkpoint_part_finish(&part, &error) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += !test_errors_has(&error, NULL, &unknown_part);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_part_finish()", wrong_count, SHORT_LINE "1,a\n", "a part that is given, and one that the run doesn't have");
}

/**
 * Use a part that was never started, one that was started without an open file, one that is
 * finished already, and none at all.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_parts_without_start(void) {
  static const struct expected_error no_part = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "checkpoint_part_finish() needs a part that was started with an open file."};
  struct checkpoint *checkpoint = test_run_start_short();
  struct checkpoint_part finished = checkpoint_part_start(checkpoint, 1);
  size_t wrong_count = (checkpoint_part_finish(&finished, NULL) != CHECKPOINT_OK);
  struct checkpoint_part never_started = {.checkpoint = NULL};
  struct checkpoint_part without_file = checkpoint_part_start(NULL, 0);
  struct checkpoint_part *const parts[] = {&finished, &never_started, &without_file, NULL};
  for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
    checkpoint_part_add_text(parts[i], "a");
    checkpoint_part_add_size(parts[i], 1);
    checkpoint_part_add_double(parts[i], 0.5);
    checkpoint_part_add_double(parts[i], (double)NAN);
    bool has_cell = parts[i] != NULL && (parts[i]->cell_count != 0 || parts[i]->status != CHECKPOINT_OK);
    wrong_count += has_cell ? 1 : 0;
    struct checkpoint_error error = test_errors_spoil();
    wrong_count += (checkpoint_part_finish(parts[i], &error) != CHECKPOINT_BAD_ARGUMENT);
    wrong_count += !test_errors_has(&error, NULL, &no_part);
    wrong_count += (checkpoint_part_finish(parts[i], NULL) != CHECKPOINT_BAD_ARGUMENT);
  }
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("four functions", wrong_count, SHORT_LINE "1\n", "a part that was never started, or is finished already");
}

/** {@inheritdoc} */
size_t run_part_cells_unit_tests(void) {
  size_t failure_count = check_each_kind();
  failure_count += check_two_parts();
  failure_count += check_refused_parts();
  failure_count += check_refused_numbers();
  failure_count += check_parts_without_start();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
