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
 * @brief Keeps the finished parts of a long calculation in a file, so that it can go on
 *   after a stop.
 *
 * The calculation, a run, has a number of parts that don't depend on each other. The
 * result of each part is a few short texts, its cells. The library writes them to the
 * file as soon as the caller has them, and gives them back when the run goes on.
 *
 * The file is a text that a person can read: one line for each value that the results
 * depend on, and then one line for each finished part, in the order in which they
 * finish: its number and its cells, as comma-separated values.
 *
 *     seed: 7
 *     input: measurements.txt
 *     3,0.25,yes
 *     0,0.5,no
 *
 * What the file promises:
 * - Only a line end says that a part is complete. What stands behind the last one was
 *   cut off by a stop, and is left out, also when it could be read.
 * - The end of the program, however it comes, loses no part for which checkpoint_add() has
 *   returned 0. A power failure can lose the parts that the system hasn't written to the disk
 *   yet, which are mostly those of the last half minute. The zero bytes that it can leave
 *   behind the last line belong to what was cut off. Before a later line, they make the file a
 *   wrong one.
 * - A run that goes on uses the same file. It takes away what was cut off, and writes
 *   nothing before its next part. So a second stop loses no more than the first one, and a
 *   full disk doesn't keep a run from going on.
 * - A file of another run is refused, and stays as it was.
 * - Only one program has the file at a time. checkpoint_create(), checkpoint_overwrite() and
 *   checkpoint_resume() refuse it while it is open, also for a second start in the same
 *   program. That ends with checkpoint_close() or checkpoint_finish(), and when the program
 *   ends or is killed.
 *
 * A part is given when it was in the file, or was given to checkpoint_add(). So a part counts
 * as given also when its line couldn't be written: the caller has it, and only the file
 * misses it. checkpoint_has_part() and checkpoint_finish() go by this rule.
 *
 * What stays with the caller:
 * - What a part is, and what its cells mean. A number comes back with the same bits when
 *   it is written with 17 digits, "%.17g", or with "%a".
 * - The path. It has to lead to the run's file until checkpoint_close() or checkpoint_finish().
 *   Both return 1 when somebody has deleted, moved or replaced the file, and leave alone what
 *   stands there. So a program with a relative path doesn't change its folder meanwhile.
 * - The threads. One at a time may call a function with the same checkpoint.
 * - A file system without locks, such as some network drives. The run goes on there, and a
 *   warning says so to liblogger. Two programs with the same file aren't noticed, and write
 *   over each other's parts, so that the file is mostly refused later.
 * - A child that fork() makes while the file is open. It has the file too, so nobody else
 *   gets it before both have closed it or ended.
 * - What the program says to its user. The library prints nothing. A function that
 *   fails sends the reason to liblogger, with the source "checkpoint", and liblogger
 *   is silent until the program adds a destination.
 *
 * It needs a system that has POSIX's rename() and flock(), such as Linux or macOS: the file
 * of a new run takes the place of an earlier one there in one step, and a lock ends with its
 * program.
 */

#ifndef CHECKPOINT_H
#define CHECKPOINT_H

#include <stddef.h>

/**
 * One value that the results depend on, such as the seed. Its line in the file is
 * "name: text".
 */
struct checkpoint_value {

  /**
   * Its name. It isn't empty, doesn't begin with a digit, and has no colon and no line
   * break.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The value. It has no line break. A long one, such as a table of settings, is given
   * as its checksum.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * The run that a file belongs to.
 */
struct checkpoint_run {

  /**
   * The path of the file. Its folder has to be there. The file of a new run has
   * ".unfinished" behind this path until its first lines are complete. What a stop leaves
   * there is used again by the next new run.
   *
   * @var const char *path.
   */
  const char *path;

  /**
   * Every value that the results depend on, in the order of the file. What isn't here
   * isn't compared, and a run with another value would go on with the wrong parts.
   *
   * @var const struct checkpoint_value *values.
   */
  const struct checkpoint_value *values;

  /**
   * How many values there are, at least 1.
   *
   * @var size_t value_count.
   */
  size_t value_count;

  /**
   * How many parts the complete run has, at least 1. Their numbers begin at 0. A run
   * with more parts can go on with the file of one with fewer. When it must not, the
   * number belongs to the values too.
   *
   * @var size_t part_count.
   */
  size_t part_count;

  /**
   * The most cells that a part has.
   *
   * @var size_t max_cell_count.
   */
  size_t max_cell_count;
};

/**
 * What checkpoint_count() found.
 */
enum checkpoint_status {

  /**
   * There is no file.
   */
  CHECKPOINT_NONE,

  /**
   * The file of a run that was stopped.
   */
  CHECKPOINT_STOPPED,

  /**
   * No answer: there may be a file, but it can't be read and written.
   */
  CHECKPOINT_FAILURE,
};

/**
 * What became of a part that was given to checkpoint_add().
 */
enum checkpoint_part_status {

  /**
   * It is in the file. This is the only answer that is 0.
   */
  CHECKPOINT_PART_WRITTEN,

  /**
   * It is refused, and isn't given. The run isn't complete before it is added in another form.
   */
  CHECKPOINT_PART_REFUSED,

  /**
   * It is given, but it isn't in the file, as on a full disk. The run can be finished without
   * it, and a run that goes on later calculates it again.
   */
  CHECKPOINT_PART_NOT_WRITTEN,
};

/**
 * The open file of a run.
 */
struct checkpoint;

/**
 * Takes a part that is in the file of a run that was stopped.
 *
 * @param size_t part
 *   The part's number. It is below the run's part_count, and comes once.
 * @param const char *const *cells
 *   The part's cells. They are only there during the call.
 * @param size_t cell_count
 *   How many there are, at most the run's max_cell_count.
 * @param void *context
 *   What the caller gave for it.
 *
 * @return int
 *   0 when it took the part; any other number when the cells are none that this run can
 *   have written.
 */
typedef int (*checkpoint_take_function)(size_t part, const char *const *cells, size_t cell_count, void *context);

/**
 * Tell whether a run was stopped, and how many parts its file has. So a program knows
 * whether to begin a run or to go on with one.
 *
 * It doesn't ask which run it was: checkpoint_resume() compares the values. Nor does it
 * ask whether a program has the file open. Every file that is there counts as one of a run.
 * It opens the file to read and to write, as checkpoint_resume() does, and changes nothing.
 *
 * @param const char *path
 *   The path of the file.
 * @param size_t *part_count_out
 *   Receives the number of parts that are complete in the file, and 0 when the answer isn't
 *   CHECKPOINT_STOPPED. A program that was killed can leave a file with 0 parts too.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_NONE when there is no file, and CHECKPOINT_STOPPED when there is one.
 *   CHECKPOINT_FAILURE when a pointer is NULL, the file can't be read and written, it is a
 *   pipe, a folder or a device without an end, anything stands behind a zero byte in it, or the
 *   memory is missing.
 */
enum checkpoint_status checkpoint_count(const char *path, size_t *part_count_out);

/**
 * Start the file of a new run. A file that is there is refused, and stays as it was:
 * checkpoint_resume() goes on with it, and checkpoint_overwrite() replaces it.
 *
 * The file gets its name when its first lines are on the disk. So a stop at any moment, also
 * a power failure, leaves no file, or one that can be read. A symbolic link that leads to no
 * file is replaced.
 *
 * @param const struct checkpoint_run *run
 *   The run. It isn't needed any more after the call.
 *
 * @return struct checkpoint*
 *   The open file, which checkpoint_close() or checkpoint_finish() closes. NULL when the run
 *   is refused, there is a file already, another program has it, it can't be written, or the
 *   memory is missing.
 */
struct checkpoint* checkpoint_create(const struct checkpoint_run *run);

/**
 * Start the file of a new run, and replace the one that is there. Its parts are lost then.
 * Without an earlier file, it does what checkpoint_create() does.
 *
 * The earlier file stays as it is until the new one gets its name, with its first lines on the
 * disk. So a stop at any moment, also a power failure, leaves one of the two. The new file has
 * the permissions of the earlier one.
 *
 * A symbolic link at the path is replaced, and the file behind it stays as it was.
 *
 * @param const struct checkpoint_run *run
 *   The run. It isn't needed any more after the call.
 *
 * @return struct checkpoint*
 *   The open file, which checkpoint_close() or checkpoint_finish() closes. NULL when the run
 *   is refused, another program has the file, the file or an earlier one can't be written, or
 *   the memory is missing. An earlier file is then as it was.
 */
struct checkpoint* checkpoint_overwrite(const struct checkpoint_run *run);

/**
 * Go on with the file of a run that was stopped.
 *
 * The values at its top must be those of the run, in the same order. Each part must be
 * one of the run, come once, and have cells that the caller's function takes. The cells can
 * have other forms of CSV than the library writes, such as quotes that nothing asks for. Only
 * what stands behind the last line end is left out, and that part has to be calculated again.
 * It is cut off the file, so that the next part stands at the end.
 *
 * @param const struct checkpoint_run *run
 *   The run. It isn't needed any more after the call.
 * @param checkpoint_take_function take_part
 *   Gets the cells of each part, in the order of the file. When the file is refused
 *   later, it has had some of them.
 * @param void *context
 *   Handed to it as it is.
 *
 * @return struct checkpoint*
 *   The open file, which checkpoint_close() or checkpoint_finish() closes, and
 *   checkpoint_has_part() says which parts it has. NULL when an argument, the run or the file
 *   is refused, another program has the file, it can't be read or written, or the memory is
 *   missing. The file then still has every complete line.
 */
struct checkpoint* checkpoint_resume(const struct checkpoint_run *run, checkpoint_take_function take_part, void *context);

/**
 * Tell whether a part is given: it was in the file, or was given to checkpoint_add(). The
 * others still have to be calculated, in a new run as in one that goes on.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part
 *   The part's number, below the run's part_count.
 *
 * @return int
 *   1 when it is given, also when its line couldn't be written, and 0 when it isn't. Also 0,
 *   with the reason logged, when the file is NULL or the run doesn't have the part.
 */
int checkpoint_has_part(const struct checkpoint *checkpoint, size_t part);

/**
 * Add a finished part, and hand it to the system at once.
 *
 * After a part that couldn't be written, as on a full disk, no other one is: it would
 * stand behind a piece of a line. The parts from before stay in the file, and the reason is
 * logged once. The run can still be calculated to its end: each part counts as given, and
 * checkpoint_finish() takes it.
 *
 * It doesn't notice that somebody has deleted the file. The end of the run does.
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part
 *   The part's number, below the run's part_count.
 * @param const char *const *cells
 *   Its cells. None has a line break; every other character may be in one. It can be
 *   NULL when there are none.
 * @param size_t cell_count
 *   How many there are, at most the run's max_cell_count.
 *
 * @return enum checkpoint_part_status
 *   CHECKPOINT_PART_WRITTEN, which is 0, when the part is in the file, and
 *   CHECKPOINT_PART_NOT_WRITTEN when it can't be written. CHECKPOINT_PART_REFUSED when a pointer
 *   is NULL, the run doesn't have the part, it is given already, or its cells are too many or
 *   have a line break. A refused part changes nothing, and can be given again once it is right.
 */
enum checkpoint_part_status checkpoint_add(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count);

/**
 * Close the file and keep it, so that the run can go on. A file without a part is deleted, as
 * checkpoint_finish() does it: there is nothing to go on with.
 *
 * @param struct checkpoint *checkpoint
 *   The open file, which is freed in every case. NULL does nothing.
 *
 * @return int
 *   0 on success, also for NULL. 1 when the file misses a part that was given, or may miss
 *   one, when the path doesn't lead to it any more, or when a file without a part can't be
 *   deleted.
 */
int checkpoint_close(struct checkpoint *checkpoint);

/**
 * Close the file of a complete run, and delete it. Call it when the results of the whole run
 * are safe somewhere else.
 *
 * A run with a part that isn't given, see checkpoint_has_part(), isn't complete. Its file is
 * closed as checkpoint_close() does it, and the reason that is logged says how many parts are
 * missing.
 *
 * When the path is a symbolic link, the link is deleted, and the file behind it stays.
 *
 * @param struct checkpoint *checkpoint
 *   The open file, which is freed in every case, also when parts are missing.
 *
 * @return int
 *   0 when the file is deleted. 1 when it is NULL, parts are missing, the path doesn't lead to
 *   it any more, or it can't be deleted.
 */
int checkpoint_finish(struct checkpoint *checkpoint);

#endif // CHECKPOINT_H
