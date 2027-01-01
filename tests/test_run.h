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
 * @file test_run.h
 * @brief The two runs of the tests, and the functions that take their parts.
 */

#ifndef TEST_RUN_H
#define TEST_RUN_H

#include <stddef.h>
#include "../include/checkpoint.h"

/**
 * The short run: the only line at the top of its file, and how many parts it has. A part has at
 * most one cell.
 */
#define SHORT_LINE "seed: 7\n"
#define SHORT_PART_COUNT 3

/**
 * The wide run: the lines at the top of its file, how many parts it has, and the most cells of
 * one.
 */
#define WIDE_LINES "seed: 7\ninput: a.txt: line 3\n"
#define WIDE_PART_COUNT 5
#define WIDE_CELL_LIMIT 2

/**
 * Three parts of the wide run, in the order in which they finished. A cell with a comma is
 * quoted.
 */
#define THREE_PARTS "3,d=1,-0.5\n0,\"a, b\",0.25\n4,c,1e-300\n"

/**
 * The room for the cells of a part as the tests keep them.
 */
#define CELLS_SIZE 64

/**
 * The length of a cell that is longer than the buffer of a stream.
 */
#define LONG_CELL_LENGTH 40000

/**
 * The short run.
 */
extern const struct checkpoint_run short_run;

/**
 * The wide run.
 */
extern const struct checkpoint_run wide_run;

/**
 * One of the two functions that end a run: checkpoint_close() or checkpoint_finish().
 *
 * @param struct checkpoint **checkpoint
 *   The address of the pointer to the open file.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   How it ended.
 */
typedef enum checkpoint_status (*end_run_function)(struct checkpoint **checkpoint, struct checkpoint_error *error);

/**
 * What came from the file of the wide run.
 */
struct taken_parts {

  /**
   * The cells of each part, with a '|' behind each.
   *
   * @var char cells[WIDE_PART_COUNT][CELLS_SIZE].
   */
  char cells[WIDE_PART_COUNT][CELLS_SIZE];

  /**
   * How many parts came.
   *
   * @var size_t count.
   */
  size_t count;
};

/**
 * Start the short run where there is no file.
 *
 * @return struct checkpoint*
 *   The open file, which the caller closes; NULL on failure.
 */
struct checkpoint* test_run_start_short(void);

/**
 * Go on with the short run, whatever the cells of its parts are.
 *
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return struct checkpoint*
 *   The open file, which the caller closes; NULL on failure.
 */
struct checkpoint* test_run_resume_short(struct checkpoint_error *error);

/**
 * Start the wide run where there is no file.
 *
 * @return struct checkpoint*
 *   The open file, which the caller closes; NULL on failure.
 */
struct checkpoint* test_run_start_wide(void);

/**
 * Go on with the wide run. A part whose first cell is "refused" is refused.
 *
 * @param struct taken_parts *parts
 *   Receives the parts of the file; it is empty before.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return struct checkpoint*
 *   The open file, which the caller closes; NULL on failure.
 */
struct checkpoint* test_run_resume_wide(struct taken_parts *parts, struct checkpoint_error *error);

/**
 * Take a part, whatever its cells are: a checkpoint_take_function.
 *
 * @param size_t part
 *   Not used.
 * @param const char *const *cells
 *   Not used.
 * @param size_t cell_count
 *   Not used.
 * @param void *context
 *   Not used.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK.
 */
enum checkpoint_status test_run_take_any(size_t part, const char *const *cells, size_t cell_count, void *context);

/**
 * Give a cell of LONG_CELL_LENGTH characters.
 *
 * @return const char*
 *   The cell, which stays.
 */
const char* test_run_long_cell(void);

#endif // TEST_RUN_H
