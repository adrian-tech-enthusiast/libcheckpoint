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
 * @file checkpoint_parts.h
 * @brief The parts of a run: which ones are given, and how a new one comes into the file.
 *
 * A part is given when it was in the file, or was added below. So a part counts as given also when
 * its line couldn't be written: the caller has it, and only the file misses it.
 *
 * Several threads may call these functions with the same run at the same time. Each call waits
 * until the one before has ended. Only a struct checkpoint_part belongs to one thread.
 */

#ifndef CHECKPOINT_PARTS_H
#define CHECKPOINT_PARTS_H

#include <stdbool.h>
#include <stddef.h>
#include "checkpoint_run.h"
#include "checkpoint_status_codes.h"

/**
 * Tell whether a part is given. The others still have to be calculated, in a new run as in one
 * that goes on.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part
 *   The part's number, below the run's part_count.
 *
 * @return bool
 *   True when it is given, also when its line couldn't be written. False when it isn't, when the
 *   run doesn't have the part, and for NULL.
 */
bool checkpoint_has_part(const struct checkpoint *checkpoint, size_t part);

/**
 * List the parts that aren't given yet. A program with several threads asks once, before they
 * start: then each one gets its parts, and none has to ask.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 * @param size_t *parts_out
 *   Receives the numbers of the parts, from the smallest one up. It may be NULL when the room is
 *   0, to ask only how many there are.
 * @param size_t room
 *   How many numbers the array has room for. The run's part_count is always enough. More than
 *   needed is fine: what stands behind the last number stays as it is.
 * @param size_t *part_count_out
 *   Receives how many parts are missing, which is 0 for a complete run. It receives SIZE_MAX for
 *   CHECKPOINT_BAD_ARGUMENT, so that no wrong call looks like a complete run.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK. CHECKPOINT_NO_ROOM when more parts are missing than the array has room for: the
 *   array stays as it is, and part_count_out receives how many there are. CHECKPOINT_BAD_ARGUMENT
 *   when a pointer is NULL that is needed.
 */
enum checkpoint_status checkpoint_find_missing_parts(const struct checkpoint *checkpoint, size_t *parts_out, size_t room, size_t *part_count_out);

/**
 * Add a finished part whose cells are texts already, and hand it to the system at once. For numbers
 * alone, checkpoint_add_doubles() is the shorter way, and checkpoint_part_start() for both.
 *
 * Several threads may add parts at the same time. Each line comes whole, in the order of the calls.
 *
 * After a part that couldn't be written, as on a full disk, no other one is: it would stand
 * behind a piece of a line. The parts from before stay in the file. Each later call gives the
 * answer and the error of the first one that failed. The run can still be calculated to its end:
 * each part counts as given, and checkpoint_finish() takes it.
 *
 * It doesn't notice that somebody has deleted the file. The end of the run does.
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part
 *   The part's number, below the run's part_count.
 * @param const char *const *cells
 *   Its cells. None has a line break. Every other character may be in one. It can be NULL when
 *   there are none.
 * @param size_t cell_count
 *   How many there are, at most the run's max_cell_count.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal, and the system's number for a write that failed. It may be
 *   NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when the part is in the file. CHECKPOINT_WRITE_FAILED when it is given but isn't
 *   in the file: the run can be finished without it, and a run that goes on later calculates it
 *   again. CHECKPOINT_BAD_ARGUMENT when the part is refused and isn't given: a pointer is NULL, the
 *   run doesn't have the part, it is given already, or its cells are too many or have a line
 *   break. A refused part changes nothing, and can be given again once it is right.
 */
enum checkpoint_status checkpoint_add(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count, struct checkpoint_error *error);

/**
 * A finished part whose cells are collected one by one. checkpoint_part_start() makes one, and
 * checkpoint_part_finish() adds it to the run and frees its memory.
 *
 * Only the functions below read or change its fields. A part of zeros was never started, and a
 * finished one is like it: no cell goes into it, and checkpoint_part_finish() gives
 * CHECKPOINT_BAD_ARGUMENT. It is used by its variable alone: a copy doesn't know what the other one
 * has.
 */
struct checkpoint_part {

  /**
   * The open file. NULL when the part wasn't started.
   *
   * @var struct checkpoint *checkpoint.
   */
  struct checkpoint *checkpoint;

  /**
   * The part's number.
   *
   * @var size_t number.
   */
  size_t number;

  /**
   * The texts of its cells, in a buffer of libstr.
   *
   * @var struct str_buffer *cells.
   */
  struct str_buffer *cells;

  /**
   * How many cells there are.
   *
   * @var size_t cell_count.
   */
  size_t cell_count;

  /**
   * CHECKPOINT_OK, or the status of the first cell that was refused.
   *
   * @var enum checkpoint_status status.
   */
  enum checkpoint_status status;

  /**
   * Why that cell was refused; NULL when none was.
   *
   * @var const char *refusal.
   */
  const char *refusal;
};

/**
 * Start a finished part, whose cells follow one by one:
 *
 *   struct checkpoint_part part = checkpoint_part_start(checkpoint, 7);
 *   checkpoint_part_add_text(&part, "north");
 *   checkpoint_part_add_double(&part, 0.25);
 *   enum checkpoint_status status = checkpoint_part_finish(&part, &error);
 *
 * Nothing is asked after each cell: checkpoint_part_finish() says once how all of it went. Until
 * then the file doesn't change, and other threads can add their parts. Each part that is started
 * has to be finished, before the run is closed: it has memory of its own.
 *
 * @param struct checkpoint *checkpoint
 *   The open file. With NULL, the part isn't started, and its finish says so.
 * @param size_t number
 *   The part's number, below the run's part_count.
 *
 * @return struct checkpoint_part
 *   The part, without a cell.
 */
struct checkpoint_part checkpoint_part_start(struct checkpoint *checkpoint, size_t number);

/**
 * Add a cell with a text.
 *
 * @param struct checkpoint_part *part
 *   The part. With NULL, nothing happens.
 * @param const char *text
 *   The text, which is copied. NULL and a line break are refused: the part takes no more cells
 *   then, and its finish gives CHECKPOINT_BAD_ARGUMENT.
 */
void checkpoint_part_add_text(struct checkpoint_part *part, const char *text);

/**
 * Add a cell with a count, in decimal digits.
 *
 * @param struct checkpoint_part *part
 *   The part. With NULL, nothing happens.
 * @param size_t number
 *   The count.
 */
void checkpoint_part_add_size(struct checkpoint_part *part, size_t number);

/**
 * Add a cell with a number, written so that it comes back with the same bits. The text is that of
 * str_write_double() of libstr, such as 0.10000000000000001, in every language, and
 * str_parse_double() reads it.
 *
 * @param struct checkpoint_part *part
 *   The part. With NULL, nothing happens.
 * @param double value
 *   The number. NaN and an infinity are refused: the part takes no more cells then, and its finish
 *   gives CHECKPOINT_NOT_FINITE.
 */
void checkpoint_part_add_double(struct checkpoint_part *part, double value);

/**
 * Finish a part: add it to the run with all of its cells, as checkpoint_add() does, and free its
 * memory.
 *
 * @param struct checkpoint_part *part
 *   The part. Afterwards it is like one that was never started, whatever the answer is.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL. When several cells were refused, it is about
 *   the first one.
 *
 * @return enum checkpoint_status
 *   The answer of checkpoint_add(). CHECKPOINT_BAD_ARGUMENT also for a cell that was refused, for
 *   NULL, and for a part that was never started or is finished already. CHECKPOINT_NOT_FINITE for
 *   a number that isn't finite, and CHECKPOINT_NO_MEMORY when there was no room for the cells. With
 *   both, the part isn't given, and can be started again.
 */
enum checkpoint_status checkpoint_part_finish(struct checkpoint_part *part, struct checkpoint_error *error);

/**
 * Add a finished part that has numbers alone, and hand it to the system at once.
 *
 * Each number is written as checkpoint_part_add_double() writes it. checkpoint_read_doubles() reads
 * the part back. Everything else is as for checkpoint_add().
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part
 *   The part's number, below the run's part_count.
 * @param const double *values
 *   Its numbers. It can be NULL when there are none.
 * @param size_t value_count
 *   How many there are, at most the run's max_cell_count.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   The answer of checkpoint_add(). CHECKPOINT_NOT_FINITE for a NaN or an infinity, and
 *   CHECKPOINT_NO_MEMORY: with both, the part isn't given, and can be added again.
 */
enum checkpoint_status checkpoint_add_doubles(struct checkpoint *checkpoint, size_t part, const double *values, size_t value_count, struct checkpoint_error *error);

/**
 * Read the cells of a part that has numbers alone. Its answer is the one that a
 * checkpoint_take_function gives:
 *
 *   return checkpoint_read_doubles(cells, cell_count, results[part].values, 3);
 *
 * @param const char *const *cells
 *   The cells of the part. It can be NULL when there are none.
 * @param size_t cell_count
 *   How many there are.
 * @param double *values_out
 *   Receives the numbers, with the same bits as those that checkpoint_add_doubles() got. After
 *   every answer but CHECKPOINT_OK, the array is as it was. It can be NULL when value_count is 0.
 * @param size_t value_count
 *   How many numbers the part has to have.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK, or CHECKPOINT_WRONG_FORM when there are more or fewer cells than value_count, or
 *   one of them is no number that str_parse_double() of libstr reads. CHECKPOINT_BAD_ARGUMENT when
 *   an array is missing.
 */
enum checkpoint_status checkpoint_read_doubles(const char *const *cells, size_t cell_count, double *values_out, size_t value_count);

#endif // CHECKPOINT_PARTS_H
