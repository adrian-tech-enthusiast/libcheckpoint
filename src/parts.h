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
 * @file parts.h
 * @brief The line of a part: check its cells and write it, read it again, and count the lines.
 */

#ifndef PARTS_H
#define PARTS_H

#include <stddef.h>
#include <stdio.h>
#include <csv_record.h>
#include "../include/checkpoint_status_codes.h"

/**
 * A part, as it comes from the caller or from its line in the file.
 */
struct checkpoint_cells {

  /**
   * Its number, from 0.
   *
   * @var size_t number.
   */
  size_t number;

  /**
   * Its cells. It can be NULL when there are none.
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
};

/**
 * A line of a file, and where it stands.
 */
struct checkpoint_line {

  /**
   * The number of the line, from 1.
   *
   * @var size_t number.
   */
  size_t number;

  /**
   * The line, its line end, and everything behind it.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * How many bytes the line has, without its line end.
   *
   * @var size_t length.
   */
  size_t length;
};

/**
 * Tell why the cells of a part can't stand in a file.
 *
 * @param const struct checkpoint_cells *part
 *   The part.
 *
 * @return const char*
 *   The first reason; NULL when each cell is right.
 */
const char* checkpoint_internal_check_cells(const struct checkpoint_cells *part);

/**
 * Write a part on a line of its own, and hand it to the system.
 *
 * @param FILE *stream
 *   The open file, which stands at its end.
 * @param const struct checkpoint_cells *part
 *   The part, whose cells were checked.
 * @param const char **fields
 *   Room for one field more than the part has cells. Nothing in it is needed afterwards.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK, or CHECKPOINT_WRITE_FAILED. A piece of the line can be in the file then.
 */
enum checkpoint_status checkpoint_internal_write_part(FILE *stream, const struct checkpoint_cells *part, const char **fields, struct checkpoint_error *error);

/**
 * Read a part from its line.
 *
 * @param const struct checkpoint_line *line
 *   The line.
 * @param struct checkpoint_cells *part_out
 *   Receives the part, on success only. Its cells belong to the record.
 * @param struct csv_record **record_out
 *   Receives the record of the line, which csv_record_destroy() frees. It receives NULL when the
 *   answer isn't CHECKPOINT_OK.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for a part, CHECKPOINT_WRONG_FORM, or CHECKPOINT_NO_MEMORY.
 */
enum checkpoint_status checkpoint_internal_read_part(const struct checkpoint_line *line, struct checkpoint_cells *part_out, struct csv_record **record_out, struct checkpoint_error *error);

/**
 * Count the parts in the lines of a file, whatever run they are of.
 *
 * @param const char *text
 *   The complete lines.
 *
 * @return size_t
 *   Their number.
 */
size_t checkpoint_internal_count_parts(const char *text);

#endif // PARTS_H
