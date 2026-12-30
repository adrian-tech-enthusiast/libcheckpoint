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
#include <csv.h>

/**
 * A part, as it comes from the caller or from its line in the file.
 */
struct checkpoint_part {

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
   * The path of the file, for the messages.
   *
   * @var const char *path.
   */
  const char *path;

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
 * @param const struct checkpoint_part *part
 *   The part.
 *
 * @return const char*
 *   The first reason; NULL when each cell is right.
 */
const char* checkpoint_internal_check_cells(const struct checkpoint_part *part);

/**
 * Write a part on a line of its own, and hand it to the system.
 *
 * @param FILE *stream
 *   The open file, which stands at its end.
 * @param const struct checkpoint_part *part
 *   The part, whose cells were checked.
 * @param const char **fields
 *   Room for one field more than the part has cells. Nothing in it is needed afterwards.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno. A piece of the line can be in the
 *   file then.
 */
int checkpoint_internal_write_part(FILE *stream, const struct checkpoint_part *part, const char **fields);

/**
 * Read a part from its line.
 *
 * @param const struct checkpoint_line *line
 *   The line.
 * @param struct checkpoint_part *part_out
 *   Receives the part, on success only. Its cells belong to the record.
 *
 * @return struct csv_record*
 *   The record of the line, which csv_record_destroy() frees; NULL on failure, with the reason
 *   logged.
 */
struct csv_record* checkpoint_internal_read_part(const struct checkpoint_line *line, struct checkpoint_part *part_out);

/**
 * Log what is wrong with a line of a file.
 *
 * @param const struct checkpoint_line *line
 *   The line.
 * @param const char *wrong_thing
 *   What stands behind the number of the line in the message, without a full stop.
 */
void checkpoint_internal_log_wrong_line(const struct checkpoint_line *line, const char *wrong_thing);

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
