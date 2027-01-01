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
 * @file part_numbers_unit_tests.c
 * @brief Tests a part that has numbers alone: how it is written, and how it is read again.
 */

#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "part_numbers_unit_tests.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * The numbers of a part, and what the file holds of them.
 */
static const double numbers[] = {0.1, -0.0, DBL_TRUE_MIN, -DBL_MAX, 1.0 / 3.0};
#define NUMBER_COUNT (sizeof(numbers) / sizeof(numbers[0]))
#define NUMBER_LINE "2,0.10000000000000001,-0,4.9406564584124654e-324,-1.7976931348623157e+308,0.33333333333333331\n"

/**
 * What stands in an array before a call that mustn't change it.
 */
#define UNTOUCHED 77.0

/**
 * Read a part into the array: a checkpoint_take_function, as a program writes it.
 *
 * @param size_t part
 *   The part. The tests have one alone.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 * @param void *context
 *   The array, with room for NUMBER_COUNT numbers.
 *
 * @return enum checkpoint_status
 *   The answer of checkpoint_read_doubles().
 */
static enum checkpoint_status take_numbers(size_t part, const char *const *cells, size_t cell_count, void *context) {
  double *values = context;
  (void)part; // The file has only this one.
  return checkpoint_read_doubles(cells, cell_count, values, NUMBER_COUNT);
}

/**
 * Count the numbers that came back with the same bits.
 *
 * @param const double *values
 *   What was read, NUMBER_COUNT of them.
 *
 * @return size_t
 *   Their number.
 */
static size_t count_same_numbers(const double *values) {
  size_t count = 0;
  for (size_t i = 0; i < NUMBER_COUNT; i++) {
    // The sign tells the two zeros apart.
    int sign = signbit(values[i]) ? 1 : 0;
    int expected_sign = signbit(numbers[i]) ? 1 : 0;
    count += (values[i] == numbers[i] && sign == expected_sign) ? 1 : 0;
  }
  return count;
}

/**
 * Write a part with one call, and read it with one call in a run that goes on.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_both_ways(void) {
  struct checkpoint_run run = short_run;
  run.max_cell_count = NUMBER_COUNT;
  checked_files_clear();
  struct checkpoint *checkpoint = checkpoint_create(&run, NULL);
  struct checkpoint_error error = test_errors_spoil();
  size_t wrong_count = (checkpoint_add_doubles(checkpoint, 2, numbers, NUMBER_COUNT, &error) != CHECKPOINT_OK);
  wrong_count += !test_errors_is_clear(&error) || !checkpoint_has_part(checkpoint, 2);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  size_t failure_count = checked_files_report("checkpoint_add_doubles()", wrong_count, SHORT_LINE NUMBER_LINE, "as many numbers as the run allows cells");

  double values[NUMBER_COUNT] = {UNTOUCHED};
  checkpoint = checkpoint_resume(&run, take_numbers, values, NULL);
  size_t same_count = count_same_numbers(values);
  failure_count += unit_test_report("checkpoint_read_doubles()", "each number comes back with the same bits", same_count == NUMBER_COUNT);
  wrong_count = (checkpoint_add_doubles(checkpoint, 0, NULL, 0, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  failure_count += checked_files_report("checkpoint_add_doubles()", wrong_count, SHORT_LINE NUMBER_LINE "0\n", "a part without a number");

  // The part without cells isn't one that take_numbers() can have written.
  error = test_errors_spoil();
  checkpoint = checkpoint_resume(&run, take_numbers, values, &error);
  bool is_refused = checkpoint == NULL && error.status == CHECKPOINT_CALLBACK_FAILED;
  return failure_count + unit_test_report("checkpoint_resume()", "a part with fewer numbers than the run reads", is_refused);
}

/**
 * A call of checkpoint_add_doubles() that is refused.
 */
struct refused_numbers {

  /**
   * What is wrong with it.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The part's number.
   *
   * @var size_t part.
   */
  size_t part;

  /**
   * The numbers.
   *
   * @var const double *values.
   */
  const double *values;

  /**
   * How many there are.
   *
   * @var size_t value_count.
   */
  size_t value_count;

  /**
   * The refusal.
   *
   * @var struct expected_error expected.
   */
  struct expected_error expected;
};

/**
 * Add parts that are refused. The file stays as it is, and the part can be added again.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refused_numbers(void) {
  static const double with_nan[] = {0.5, (double)NAN};
  static const double with_infinity[] = {-(double)INFINITY, 0.5};
  static const struct refused_numbers cases[] = {
    {"no array, but a count", 1, NULL, 1, {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "checkpoint_add_doubles() needs an open file and the numbers of the part."}},
    {"a number more than the run allows cells", 1, numbers, 3, {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "a part has more numbers than the run allows cells."}},
    {"a count that is far too large", 1, numbers, SIZE_MAX, {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "a part has more numbers than the run allows cells."}},
    {"a NaN behind a right number", 1, with_nan, 2, {CHECKPOINT_NOT_FINITE, CHECKPOINT_STEP_NONE, 0, 0, "a number of a part isn't finite."}},
    {"an infinity in front of a right number", 1, with_infinity, 2, {CHECKPOINT_NOT_FINITE, CHECKPOINT_STEP_NONE, 0, 0, "a number of a part isn't finite."}},
    {"numbers of a part that the run doesn't have", SHORT_PART_COUNT, numbers, 1, {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "the run doesn't have the part that was added."}},
    {"numbers of a part that is given already", 0, numbers, 1, {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, "a part was added for the second time."}},
  };
  struct checkpoint_run run = short_run;
  run.max_cell_count = 2;
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    checked_files_clear();
    struct checkpoint *checkpoint = checkpoint_create(&run, NULL);
    size_t wrong_count = (checkpoint_add_doubles(checkpoint, 0, numbers, 1, NULL) != CHECKPOINT_OK);
    struct checkpoint_error error = test_errors_spoil();
    enum checkpoint_status status = checkpoint_add_doubles(checkpoint, cases[i].part, cases[i].values, cases[i].value_count, &error);
    wrong_count += status != cases[i].expected.status || checkpoint_has_part(checkpoint, 1);
    wrong_count += !test_errors_has(&error, NULL, &cases[i].expected);
    wrong_count += (checkpoint_add_doubles(checkpoint, 1, with_nan, 1, NULL) != CHECKPOINT_OK);
    wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
    failure_count += checked_files_report("checkpoint_add_doubles()", wrong_count, SHORT_LINE "0,0.10000000000000001\n1,0.5\n", cases[i].name);
  }
  struct checkpoint_error error = test_errors_spoil();
  enum checkpoint_status status = checkpoint_add_doubles(NULL, 1, numbers, 1, &error);
  bool is_refused = status == CHECKPOINT_BAD_ARGUMENT && test_errors_has(&error, NULL, &cases[0].expected);
  return failure_count + unit_test_report("checkpoint_add_doubles()", "no open file", is_refused);
}

/**
 * Cells that checkpoint_read_doubles() refuses.
 */
struct refused_cells {

  /**
   * What is wrong with them.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The cells. The last ones can be missing.
   *
   * @var const char *cells[3].
   */
  const char *cells[3];

  /**
   * How many there are.
   *
   * @var size_t cell_count.
   */
  size_t cell_count;
};

/**
 * Read cells that aren't the two numbers of a part. The array stays as it was, also where a cell in
 * front of the wrong one is right.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refused_cells(void) {
  static const struct refused_cells cases[] = {
    {"a number too few", {"0.5"}, 1},
    {"a number too many", {"0.5", "1", "2"}, 3},
    {"no cell", {NULL}, 0},
    {"a text behind a number", {"0.5", "north"}, 2},
    {"an empty cell", {"0.5", ""}, 2},
    {"a number with a space", {"0.5", "1 "}, 2},
    {"nan", {"0.5", "nan"}, 2},
    {"a number that is too large for a double", {"0.5", "1e999"}, 2},
    {"a cell that is missing", {"0.5", NULL}, 2},
  };
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    double values[2] = {UNTOUCHED, UNTOUCHED};
    enum checkpoint_status status = checkpoint_read_doubles(cases[i].cells, cases[i].cell_count, values, 2);
    bool is_untouched = values[0] == UNTOUCHED && values[1] == UNTOUCHED;
    failure_count += unit_test_report("checkpoint_read_doubles()", cases[i].name, status == CHECKPOINT_WRONG_FORM && is_untouched);
  }
  return failure_count;
}

/**
 * Read without cells, and without an array.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_missing_arrays(void) {
  static const char *const cells[] = {"0.5"};
  double value = UNTOUCHED;
  size_t wrong_count = (checkpoint_read_doubles(NULL, 1, &value, 1) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += (checkpoint_read_doubles(cells, 1, NULL, 1) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += (value != UNTOUCHED);
  size_t failure_count = unit_test_report("checkpoint_read_doubles()", "an array that is missing", wrong_count == 0);
  enum checkpoint_status status = checkpoint_read_doubles(NULL, 0, NULL, 0);
  return failure_count + unit_test_report("checkpoint_read_doubles()", "a part without a number", status == CHECKPOINT_OK);
}

/** {@inheritdoc} */
size_t run_part_numbers_unit_tests(void) {
  size_t failure_count = check_both_ways();
  failure_count += check_refused_numbers();
  failure_count += check_refused_cells();
  failure_count += check_missing_arrays();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
