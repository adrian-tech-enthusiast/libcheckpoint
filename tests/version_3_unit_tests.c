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
 * @file version_3_unit_tests.c
 * @brief Tests that a file which version 3 has written is one of this version too.
 */

#include <stdbool.h>
#include <string.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "version_3_unit_tests.h"

/**
 * The file that version 3.1.1 wrote for the run below, byte for byte. That run was closed after its
 * third part, and went on. Nobody changes this text: when a test needs another one, the files of
 * the library's users don't fit any more either.
 */
#define VERSION_3_FILE \
  "seed: 7\n" \
  "input: gr\xC3\xB6\xC3\x9F" "e, \"a\": 1.csv\n" \
  "note: \n" \
  "3,\"a, b\",0.10000000000000001,\n" \
  "0\n" \
  "11,\"say \"\"yes\"\"\",-0\n" \
  "7,\"\r\",\xE2\x82\xAC\t1, \n" \
  "5,\n" \
  "1,4.9406564584124654e-324\n"

/**
 * The most cells of a part of that run.
 */
#define CELL_LIMIT 3

/**
 * A part of that run.
 */
struct old_part {

  /**
   * Its number.
   *
   * @var size_t number.
   */
  size_t number;

  /**
   * Its cells.
   *
   * @var const char *cells[CELL_LIMIT].
   */
  const char *cells[CELL_LIMIT];

  /**
   * How many there are.
   *
   * @var size_t cell_count.
   */
  size_t cell_count;
};

/**
 * The parts, in the order in which they were added.
 */
static const struct old_part parts[] = {
  {3, {"a, b", "0.10000000000000001", ""}, 3},
  {0, {NULL}, 0},
  {11, {"say \"yes\"", "-0"}, 2},
  {7, {"\r", "\xE2\x82\xAC\t1", " "}, 3},
  {5, {""}, 1},
  {1, {"4.9406564584124654e-324"}, 1},
};

/**
 * Their number.
 */
#define PART_COUNT (sizeof(parts) / sizeof(parts[0]))

/**
 * What that run depended on.
 */
static const struct checkpoint_value values[] = {
  {.name = "seed", .text = "7"},
  {.name = "input", .text = "gr\xC3\xB6\xC3\x9F" "e, \"a\": 1.csv"},
  {.name = "note", .text = ""},
};

/**
 * That run.
 */
static const struct checkpoint_run old_run = {
  .path = TEST_PATH,
  .values = values,
  .value_count = sizeof(values) / sizeof(values[0]),
  .part_count = 12,
  .max_cell_count = CELL_LIMIT,
  .lock = CHECKPOINT_LOCK_NEEDED,
};

/**
 * Compare a part of the file with the one that was added: a checkpoint_take_function.
 *
 * @param size_t part
 *   The part.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 * @param void *context
 *   A size_t with the number of parts that came before.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when it is the next one of the list above; otherwise CHECKPOINT_WRONG_FORM.
 */
static enum checkpoint_status take_old_part(size_t part, const char *const *cells, size_t cell_count, void *context) {
  size_t *taken_count = context;
  if (*taken_count == PART_COUNT) {
    return CHECKPOINT_WRONG_FORM;
  }
  const struct old_part *expected = &parts[*taken_count];
  bool is_same = part == expected->number && cell_count == expected->cell_count;
  for (size_t i = 0; is_same && i < cell_count; i++) {
    is_same = (strcmp(cells[i], expected->cells[i]) == 0);
  }
  (*taken_count)++;
  return is_same ? CHECKPOINT_OK : CHECKPOINT_WRONG_FORM;
}

/**
 * Write the run of version 3 with this version.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_same_file(void) {
  checked_files_clear();
  struct checkpoint *checkpoint = checkpoint_create(&old_run, NULL);
  size_t wrong_count = 0;
  for (size_t i = 0; i < PART_COUNT; i++) {
    wrong_count += (checkpoint_add(checkpoint, parts[i].number, parts[i].cells, parts[i].cell_count, NULL) != CHECKPOINT_OK);
  }
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_add()", wrong_count, VERSION_3_FILE, "the same bytes as version 3.1.1");
}

/**
 * Go on with the file of version 3, and add a part.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_old_run_goes_on(void) {
  size_t wrong_count = checked_files_write(VERSION_3_FILE);
  size_t taken_count = 0;
  struct checkpoint *checkpoint = checkpoint_open(&old_run, take_old_part, &taken_count, NULL);
  wrong_count += checkpoint == NULL || taken_count != PART_COUNT;
  size_t missing_count = 0;
  enum checkpoint_status status = checkpoint_find_missing_parts(checkpoint, NULL, 0, &missing_count);
  wrong_count += status != CHECKPOINT_NO_ROOM || missing_count != old_run.part_count - PART_COUNT;
  double number = 0.25;
  wrong_count += (checkpoint_add_doubles(checkpoint, 2, &number, 1, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_open()", wrong_count, VERSION_3_FILE "2,0.25\n", "a run that version 3.1.1 has begun goes on");
}

/** {@inheritdoc} */
size_t run_version_3_unit_tests(void) {
  size_t failure_count = check_same_file();
  failure_count += check_old_run_goes_on();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
