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
 * @file checkpoint.h
 * @brief Keeps the finished parts of a long calculation in a file, so that it can go on after a
 *   stop.
 *
 * The calculation, a run, has a number of parts that don't depend on each other. The result of
 * each part is a few short texts, its cells. The library writes them to the file as soon as the
 * caller has them, and gives them back when the run goes on.
 *
 * The file is a text that a person can read: one line for each value that the results depend on,
 * and then one line for each finished part, in the order in which they finish: its number and its
 * cells, as comma-separated values.
 *
 *     seed: 7
 *     input: measurements.txt
 *     3,0.25,yes
 *     0,0.5,no
 *
 * What the file promises:
 * - Only a line end says that a part is complete. What stands behind the last one was cut off by
 *   a stop, and is left out, also when it could be read.
 * - The end of the program, however it comes, loses no part for which checkpoint_add() has given
 *   CHECKPOINT_OK. A power failure can lose the parts that the system hasn't written to the disk
 *   yet, which are mostly those of the last half minute. The zero bytes that it can leave behind
 *   the last line belong to what was cut off. Before a later line, they make the file a wrong one.
 * - A run that goes on uses the same file. It takes away what was cut off, and writes nothing
 *   before its next part. So a second stop loses no more than the first one, and a full disk
 *   doesn't keep a run from going on.
 * - A file of another run is refused, and stays as it was.
 * - Only one program has the file at a time. checkpoint_open() and the other calls that
 *   open it refuse it while it is open, also for a second start in the same program.
 *   That ends with checkpoint_close() or checkpoint_finish(), and when the program ends or is
 *   killed.
 *
 * What stays with the caller:
 * - What a part is, and what its cells mean. A number comes back with the same bits when
 *   checkpoint_part_add_double() writes it and str_parse_double() of libstr reads it.
 * - The path. It has to lead to the run's file until checkpoint_close() or checkpoint_finish().
 *   Both give CHECKPOINT_REPLACED when somebody has deleted, moved or replaced the file, and leave
 *   alone what stands there. So a program with a relative path doesn't change its folder
 *   meanwhile.
 * - The end of its threads. Several may add parts at the same time, and ask which ones are given.
 *   But checkpoint_close() and checkpoint_finish() need the run alone, as every call that opens it.
 * - A drive without locks, such as some network drives. The run says with enum checkpoint_lock
 *   what has to happen there.
 * - A child that fork() makes while the file is open. It has the file too, so nobody else gets it
 *   before both have closed it or ended.
 * - What the program says to its user. The library prints and logs nothing. Each call gives a
 *   status, and checkpoint_error_text() gives a sentence for the log of the program.
 *
 * It needs a system that has POSIX's rename() and flock(), such as Linux or macOS: the file of a
 * new run takes the place of an earlier one there in one step, and a lock ends with its program.
 */

#ifndef CHECKPOINT_H
#define CHECKPOINT_H

#include "checkpoint_parts.h"
#include "checkpoint_run.h"
#include "checkpoint_status_codes.h"

#endif // CHECKPOINT_H
