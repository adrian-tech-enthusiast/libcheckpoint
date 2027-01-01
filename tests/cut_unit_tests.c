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
 * @file cut_unit_tests.c
 * @brief Tests how a run goes on with a file that was cut off by a stop, after each of its bytes.
 */

/**
 * For stat(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <test.h>
#include <test_files.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "cut_unit_tests.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * The file before the stop, and how many of its lines come before the parts.
 */
#define WHOLE_TEXT WIDE_LINES THREE_PARTS
#define VALUE_COUNT 2

/**
 * The refusals of a file that was cut off inside its first lines.
 */
#define NO_SEED "'" TEST_PATH "' is from another run: it has no value 'seed' at this place."
#define NO_INPUT "'" TEST_PATH "' is from another run: it has no value 'input' at this place."

/**
 * The room for the text of a file.
 */
#define TEXT_SIZE 1024

/**
 * The part that is added after the stop.
 */
#define NEW_PART 2

/**
 * A file that was cut off.
 */
struct cut_file {

  /**
   * Its bytes.
   *
   * @var char bytes[TEXT_SIZE].
   */
  char bytes[TEXT_SIZE];

  /**
   * How many there are, with the zeros at the end.
   *
   * @var size_t length.
   */
  size_t length;

  /**
   * Its complete lines, as a text.
   *
   * @var char lines[TEXT_SIZE].
   */
  char lines[TEXT_SIZE];

  /**
   * How many complete lines there are, with those before the parts.
   *
   * @var size_t line_count.
   */
  size_t line_count;
};

/**
 * Cut the file off, and find its complete lines.
 *
 * @param size_t length
 *   After how many bytes.
 * @param size_t zero_count
 *   How many zeros a power failure leaves behind them.
 *
 * @return struct cut_file
 *   The file.
 */
static struct cut_file cut_whole_file(size_t length, size_t zero_count) {
  struct cut_file cut = {.length = length + zero_count};
  memcpy(cut.bytes, WHOLE_TEXT, length);
  size_t lines_length = 0;
  for (const char *line_end = strchr(cut.bytes, '\n'); line_end != NULL; line_end = strchr(&line_end[1], '\n')) {
    lines_length = (size_t)(&line_end[1] - cut.bytes);
    cut.line_count++;
  }
  memcpy(cut.lines, cut.bytes, lines_length);
  return cut;
}

/**
 * Go on with a file that was cut off inside its first lines: it is refused, and stays.
 *
 * @param const struct cut_file *cut
 *   The file.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t refuse_cut_values(const struct cut_file *cut) {
  const char *text = (cut->line_count == 0) ? NO_SEED : NO_INPUT;
  const struct expected_error expected = {CHECKPOINT_OTHER_RUN, CHECKPOINT_STEP_CHECK, 0, 0, text};
  struct checkpoint_error error = test_errors_spoil();
  struct taken_parts parts = {.count = 0};
  size_t wrong_count = unit_test_write_bytes(TEST_PATH, cut->bytes, cut->length);
  wrong_count += (test_run_resume_wide(&parts, &error) != NULL);
  wrong_count += !test_errors_has(&error, TEST_PATH, &expected);
  wrong_count += !checked_files_are_bytes(cut->bytes, cut->length);
  return wrong_count;
}

/**
 * Write down which parts have to come from a cut file.
 *
 * @param const struct cut_file *cut
 *   The file.
 * @param const char **expected
 *   Receives the cells of each complete part, as struct taken_parts has them. The others stay
 *   as they are.
 */
static void expect_complete_parts(const struct cut_file *cut, const char **expected) {
  static const size_t numbers[] = {3, 0, 4};
  static const char *const kept_cells[] = {"d=1|-0.5|", "a, b|0.25|", "c|1e-300|"};
  for (size_t i = 0; i < cut->line_count - VALUE_COUNT; i++) {
    expected[numbers[i]] = kept_cells[i];
  }
}

/**
 * Compare what came from a file with the parts that had to come. No other one may be there.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file, which says the parts that are given.
 * @param const struct taken_parts *parts
 *   What came.
 * @param const char *const *expected
 *   The cells of each part, as struct taken_parts has them; NULL for a part that isn't there.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t compare_parts(const struct checkpoint *checkpoint, const struct taken_parts *parts, const char *const *expected) {
  size_t wrong_count = 0;
  size_t expected_count = 0;
  for (size_t part = 0; part < WIDE_PART_COUNT; part++) {
    bool is_given = (expected[part] != NULL);
    const char *cells = is_given ? expected[part] : "";
    wrong_count += (checkpoint_has_part(checkpoint, part) != is_given);
    wrong_count += (strcmp(parts->cells[part], cells) != 0);
    expected_count += is_given ? 1 : 0;
  }
  return wrong_count + (parts->count != expected_count);
}

/**
 * Go on twice with a file that was cut off behind its first lines. The piece at the end is gone
 * before a new part comes.
 *
 * @param const struct cut_file *cut
 *   The file.
 * @param const char *new_cell
 *   The only cell of the new part.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t go_on_twice(const struct cut_file *cut, const char *new_cell) {
  const char *expected[WIDE_PART_COUNT] = {NULL};
  expect_complete_parts(cut, expected);
  struct taken_parts parts = {.count = 0};
  struct checkpoint *checkpoint = test_run_resume_wide(&parts, NULL);
  size_t wrong_count = compare_parts(checkpoint, &parts, expected);
  wrong_count += !checked_files_are(cut->lines);
  wrong_count += (checkpoint_add(checkpoint, NEW_PART, &new_cell, 1, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);

  char new_cells[CELLS_SIZE];
  (void)snprintf(new_cells, sizeof(new_cells), "%s|", new_cell);
  expected[NEW_PART] = new_cells;
  struct taken_parts next_parts = {.count = 0};
  checkpoint = test_run_resume_wide(&next_parts, NULL);
  wrong_count += compare_parts(checkpoint, &next_parts, expected);
  return wrong_count + (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
}

/**
 * Count the parts of a file that was cut off behind its first lines, and go on with it. It stays
 * the same file, with one more part.
 *
 * @param const struct cut_file *cut
 *   The file.
 * @param const char *new_cell
 *   The only cell of the new part.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t go_on_with_cut_parts(const struct cut_file *cut, const char *new_cell) {
  char expected[TEXT_SIZE + CELLS_SIZE];
  (void)snprintf(expected, sizeof(expected), "%s2,%s\n", cut->lines, new_cell);
  struct stat before = {.st_ino = 0};
  struct stat after = {.st_ino = 0};
  size_t count = 99;
  size_t wrong_count = unit_test_write_bytes(TEST_PATH, cut->bytes, cut->length);
  wrong_count += (stat(TEST_PATH, &before) != 0);
  wrong_count += (checkpoint_count(TEST_PATH, &count, NULL) != CHECKPOINT_STOPPED_RUN);
  wrong_count += (count != cut->line_count - VALUE_COUNT);
  wrong_count += go_on_twice(cut, new_cell);
  wrong_count += !checked_files_are(expected);
  wrong_count += (stat(TEST_PATH, &after) != 0);
  return wrong_count + (after.st_ino != before.st_ino);
}

/**
 * Check a file that was cut off. The new part is once shorter and once longer than every piece.
 *
 * @param size_t length
 *   After how many bytes.
 * @param size_t zero_count
 *   How many zeros a power failure leaves behind them.
 *
 * @return size_t
 *   0 when it is right; otherwise 1, and a line says which file it is.
 */
static size_t check_cut_file(size_t length, size_t zero_count) {
  struct cut_file cut = cut_whole_file(length, zero_count);
  size_t wrong_count = 0;
  if (cut.line_count < VALUE_COUNT) {
    wrong_count = refuse_cut_values(&cut);
  } else {
    wrong_count = go_on_with_cut_parts(&cut, "");
    wrong_count += go_on_with_cut_parts(&cut, "a cell that is longer than every piece");
  }
  if (wrong_count == 0) {
    return 0;
  }
  printf("The file that is cut after %zu bytes, with %zu zeros behind it, is wrong.\n", length, zero_count);
  return 1;
}

/** {@inheritdoc} */
size_t run_cut_unit_tests(void) {
  static const size_t zero_counts[] = {0, 1, 20};
  size_t wrong_count = 0;
  for (size_t length = 0; length < sizeof(WHOLE_TEXT); length++) {
    for (size_t i = 0; i < sizeof(zero_counts) / sizeof(zero_counts[0]); i++) {
      wrong_count += check_cut_file(length, zero_counts[i]);
    }
  }
  size_t failure_count = unit_test_report("checkpoint_resume()", "a file that is cut after each of its bytes, with and without zeros behind it", wrong_count == 0);
  checked_files_clear(); // The last test's file.
  return failure_count;
}
