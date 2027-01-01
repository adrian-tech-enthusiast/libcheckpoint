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
 * A part is given when it was in the file, or was given to checkpoint_add(). So a part counts as
 * given also when its line couldn't be written: the caller has it, and only the file misses it.
 *
 * Several threads may call these functions with the same run at the same time. Each call waits
 * until the one before has ended.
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
 * Add a finished part, and hand it to the system at once.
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

#endif // CHECKPOINT_PARTS_H
