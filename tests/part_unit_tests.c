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
 * @file part_unit_tests.c
 * @brief Tests what becomes of the parts that are added: in the file, and when the run goes on.
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "part_unit_tests.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * A number that no call gives: it was there before.
 */
#define UNTOUCHED 77

/**
 * Start a run, add three parts, and close it.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_new_file(void) {
  static const char *const cells[][WIDE_CELL_LIMIT] = {{"d=1", "-0.5"}, {"a, b", "0.25"}, {"c", "1e-300"}};
  static const size_t parts[] = {3, 0, 4};
  struct checkpoint *checkpoint = test_run_start_wide();
  size_t failure_count = checked_files_report("checkpoint_create()", checkpoint == NULL, WIDE_LINES, "the first lines are there at once");
  size_t missing_count = 0;
  for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
    missing_count += (checkpoint_add(checkpoint, parts[i], cells[i], WIDE_CELL_LIMIT, NULL) != CHECKPOINT_OK);
  }
  failure_count += checked_files_report("checkpoint_add()", missing_count, WIDE_LINES THREE_PARTS, "each part is in the file before it is closed");
  size_t close_count = (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  close_count += (checkpoint != NULL);
  return failure_count + checked_files_report("checkpoint_close()", close_count, WIDE_LINES THREE_PARTS, "the file of a run that isn't complete stays");
}

/**
 * A part whose cells hold something special.
 */
struct cell_case {

  /**
   * The cells.
   *
   * @var const char *cells[WIDE_CELL_LIMIT].
   */
  const char *cells[WIDE_CELL_LIMIT];

  /**
   * How many there are.
   *
   * @var size_t cell_count.
   */
  size_t cell_count;

  /**
   * The cells with a '|' behind each.
   *
   * @var const char *kept_cells.
   */
  const char *kept_cells;
};

/**
 * One part for each kind of cell.
 */
static const struct cell_case cell_cases[WIDE_PART_COUNT] = {
  {{"a \"b\"", ",;"}, 2, "a \"b\"|,;|"},
  {{"", " "}, 2, "| |"},
  {{"\r", "\xC3\xA9"}, 2, "\r|\xC3\xA9|"},
  {{"0x1.8p+1", NULL}, 1, "0x1.8p+1|"},
  {{NULL, NULL}, 0, ""},
};

/**
 * What the file has for them, as RFC 4180 asks.
 */
#define CELL_CASES_TEXT WIDE_LINES "0,\"a \"\"b\"\"\",\",;\"\n1,, \n2,\"\r\",\xC3\xA9\n3,0x1.8p+1\n4\n"

/**
 * Add a part with each kind of cell.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_added_cells(void) {
  struct checkpoint *checkpoint = test_run_start_wide();
  size_t wrong_count = 0;
  for (size_t part = 0; part < WIDE_PART_COUNT; part++) {
    size_t cell_count = cell_cases[part].cell_count;
    const char *const *cells = (cell_count == 0) ? NULL : cell_cases[part].cells;
    wrong_count += (checkpoint_add(checkpoint, part, cells, cell_count, NULL) != CHECKPOINT_OK);
  }
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_add()", wrong_count, CELL_CASES_TEXT, "quotes, commas, empty cells, a CR, another alphabet, and no cells");
}

/**
 * Go on with a file that has each kind of cell: they come back as they were.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_taken_cells(void) {
  struct taken_parts parts = {.count = 0};
  size_t wrong_count = checked_files_write(CELL_CASES_TEXT);
  struct checkpoint *checkpoint = test_run_resume_wide(&parts, NULL);
  wrong_count += (parts.count != WIDE_PART_COUNT);
  for (size_t part = 0; part < WIDE_PART_COUNT; part++) {
    wrong_count += (strcmp(parts.cells[part], cell_cases[part].kept_cells) != 0);
    wrong_count += !checkpoint_has_part(checkpoint, part);
  }
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_resume()", wrong_count, CELL_CASES_TEXT, "each cell comes back as it was");
}

/**
 * Go on with a file whose cells have quotes that nothing asks for, as another program writes
 * them. They come back without the quotes, and the line stays as it is.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_needless_quotes(void) {
  static const char text[] = WIDE_LINES "2,\"0.25\",\"yes\"\n";
  struct taken_parts parts = {.count = 0};
  size_t wrong_count = checked_files_write(text);
  struct checkpoint *checkpoint = test_run_resume_wide(&parts, NULL);
  wrong_count += (parts.count != 1);
  wrong_count += (strcmp(parts.cells[2], "0.25|yes|") != 0);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_resume()", wrong_count, text, "quotes that nothing asks for");
}

/**
 * Add a cell that is longer than the buffer of a stream.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_long_cell(void) {
  static char expected[sizeof(WIDE_LINES "2,\n") + LONG_CELL_LENGTH];
  const char *const cells[] = {test_run_long_cell()};
  (void)snprintf(expected, sizeof(expected), WIDE_LINES "2,%s\n", cells[0]);
  struct checkpoint *checkpoint = test_run_start_wide();
  size_t wrong_count = (checkpoint_add(checkpoint, 2, cells, 1, NULL) != CHECKPOINT_OK);
  wrong_count += !checked_files_are(expected);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_add()", wrong_count, expected, "a cell of 40,000 characters");
}

/**
 * A part that is refused.
 */
struct refused_part {

  /**
   * Its number.
   *
   * @var size_t part.
   */
  size_t part;

  /**
   * Its cells.
   *
   * @var const char *const *cells.
   */
  const char *const *cells;

  /**
   * How many there are.
   *
   * @var size_t cell_count.
   */
  size_t cell_count;

  /**
   * The sentence.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * The cells of a part that is taken, with one more than a part of the run has.
 */
static const char *const good_cells[] = {"1", "2", "3"};

/**
 * Add parts that are refused, to a run whose file has part 3.
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t add_refused_parts(struct checkpoint *checkpoint) {
  static const char *const missing_cell[] = {"1", NULL};
  static const char *const broken_cell[] = {"1\n2"};
  static const struct refused_part cases[] = {
    {WIDE_PART_COUNT, good_cells, 1, "the run doesn't have the part that was added."},
    {3, good_cells, 1, "a part was added for the second time."},
    {1, good_cells, WIDE_CELL_LIMIT + 1, "a part has more cells than the run allows."},
    {1, NULL, 1, "a part has no cells, but a number of them."},
    {1, missing_cell, 2, "a cell of a part is missing."},
    {1, broken_cell, 1, "a cell of a part has a line break."},
  };
  size_t wrong_count = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    const struct expected_error expected = {CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, 0, 0, cases[i].text};
    struct checkpoint_error error = test_errors_spoil();
    wrong_count += (checkpoint_add(checkpoint, cases[i].part, cases[i].cells, cases[i].cell_count, &error) != CHECKPOINT_BAD_ARGUMENT);
    wrong_count += !test_errors_has(&error, TEST_PATH, &expected);
  }
  return wrong_count;
}

/**
 * Check that the file doesn't change with a refused part, and that the next part is taken.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_refused_parts(void) {
  struct taken_parts parts = {.count = 0};
  size_t wrong_count = checked_files_write(WIDE_LINES "3,1\n");
  struct checkpoint *checkpoint = test_run_resume_wide(&parts, NULL);
  wrong_count += add_refused_parts(checkpoint);
  size_t failure_count = checked_files_report("checkpoint_add()", wrong_count, WIDE_LINES "3,1\n", "six parts that are refused");

  // A part that was added by this program is given too.
  wrong_count = (checkpoint_add(checkpoint, 1, good_cells, WIDE_CELL_LIMIT, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_add(checkpoint, 1, good_cells, WIDE_CELL_LIMIT, NULL) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return failure_count + checked_files_report("checkpoint_add()", wrong_count, WIDE_LINES "3,1\n1,1,2\n", "a part after a refused one, but only once");
}

/**
 * Count the parts of a file.
 *
 * @param const char *text
 *   What the file holds.
 * @param size_t expected_count
 *   How many parts these are.
 * @param const char *name
 *   Which check it is.
 *
 * @return size_t
 *   0 when the number is right, and the file is as it was; otherwise 1.
 */
static size_t check_count(const char *text, size_t expected_count, const char *name) {
  size_t count = 99;
  size_t wrong_count = checked_files_write(text);
  wrong_count += (checkpoint_count(TEST_PATH, &count, NULL) != CHECKPOINT_STOPPED_RUN);
  wrong_count += (count != expected_count);
  return checked_files_report("checkpoint_count()", wrong_count, text, name);
}

/**
 * Check what counts as a part: a line that begins with a digit and is complete. Neither the
 * run nor the rest of the file matters.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_counts(void) {
  static const char text[] = "a: 1\n-1\n0,x\n9\n:5\n\n003,x\n\"3\",x\n00\n4 ,x\n99999999999999999999999\n4";
  size_t failure_count = check_count(text, 2, "two complete lines that begin with the number of a part");
  return failure_count + check_count("", 0, "an empty file");
}

/**
 * A question for the missing parts of a file that misses the parts 1 and 2.
 */
struct missing_case {

  /**
   * The name of the check.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * How many numbers the array has room for. Without any room, there is no array.
   *
   * @var size_t room.
   */
  size_t room;

  /**
   * The answer.
   *
   * @var enum checkpoint_status status.
   */
  enum checkpoint_status status;

  /**
   * What the array holds afterwards. Before, each number is UNTOUCHED.
   *
   * @var size_t parts[WIDE_PART_COUNT].
   */
  size_t parts[WIDE_PART_COUNT];
};

/**
 * Ask for the missing parts with an array of each size.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_missing_parts(void) {
  static const struct missing_case cases[] = {
    {"room for every part of the run", WIDE_PART_COUNT, CHECKPOINT_OK, {1, 2, UNTOUCHED, UNTOUCHED, UNTOUCHED}},
    {"room for the missing ones", 2, CHECKPOINT_OK, {1, 2, UNTOUCHED, UNTOUCHED, UNTOUCHED}},
    {"one number too few", 1, CHECKPOINT_NO_ROOM, {UNTOUCHED, UNTOUCHED, UNTOUCHED, UNTOUCHED, UNTOUCHED}},
    {"no array, to ask for their number", 0, CHECKPOINT_NO_ROOM, {UNTOUCHED, UNTOUCHED, UNTOUCHED, UNTOUCHED, UNTOUCHED}},
  };
  size_t failure_count = checked_files_write(WIDE_LINES THREE_PARTS);
  struct taken_parts taken = {.count = 0};
  struct checkpoint *checkpoint = test_run_resume_wide(&taken, NULL);
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    size_t parts[WIDE_PART_COUNT] = {UNTOUCHED, UNTOUCHED, UNTOUCHED, UNTOUCHED, UNTOUCHED};
    size_t count = UNTOUCHED;
    enum checkpoint_status status = checkpoint_find_missing_parts(checkpoint, (cases[i].room > 0) ? parts : NULL, cases[i].room, &count);
    size_t wrong_count = status != cases[i].status || count != 2;
    for (size_t j = 0; j < WIDE_PART_COUNT; j++) {
      wrong_count += (parts[j] != cases[i].parts[j]);
    }
    failure_count += unit_test_report("checkpoint_find_missing_parts()", cases[i].name, wrong_count == 0);
  }
  return failure_count + (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
}

/**
 * Ask for the missing parts of a complete run, and with each pointer that is missing.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_missing_parts_at_the_end(void) {
  static const char *const cells[] = {"a"};
  size_t parts[SHORT_PART_COUNT] = {UNTOUCHED};
  size_t count = UNTOUCHED;
  struct checkpoint *checkpoint = test_run_start_short();
  size_t wrong_count = (checkpoint_find_missing_parts(NULL, parts, SHORT_PART_COUNT, &count) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += (count != SIZE_MAX);
  count = UNTOUCHED;
  wrong_count += (checkpoint_find_missing_parts(checkpoint, NULL, 1, &count) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += (count != SIZE_MAX);
  wrong_count += (checkpoint_find_missing_parts(checkpoint, parts, SHORT_PART_COUNT, NULL) != CHECKPOINT_BAD_ARGUMENT);
  wrong_count += (parts[0] != UNTOUCHED);
  size_t failure_count = unit_test_report("checkpoint_find_missing_parts()", "a pointer that is missing", wrong_count == 0);
  wrong_count = 0;
  for (size_t part = 0; part < SHORT_PART_COUNT; part++) {
    wrong_count += (checkpoint_add(checkpoint, part, cells, 1, NULL) != CHECKPOINT_OK);
  }
  wrong_count += checkpoint_find_missing_parts(checkpoint, NULL, 0, &count) != CHECKPOINT_OK || count != 0;
  wrong_count += checkpoint_find_missing_parts(checkpoint, parts, SHORT_PART_COUNT, &count) != CHECKPOINT_OK || count != 0;
  wrong_count += (parts[0] != UNTOUCHED);
  wrong_count += (checkpoint_finish(&checkpoint, NULL) != CHECKPOINT_OK);
  return failure_count + unit_test_report("checkpoint_find_missing_parts()", "a complete run", wrong_count == 0);
}

/** {@inheritdoc} */
size_t run_part_unit_tests(void) {
  size_t failure_count = check_new_file();
  failure_count += check_added_cells();
  failure_count += check_taken_cells();
  failure_count += check_needless_quotes();
  failure_count += check_long_cell();
  failure_count += check_refused_parts();
  failure_count += check_counts();
  failure_count += check_missing_parts();
  failure_count += check_missing_parts_at_the_end();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
