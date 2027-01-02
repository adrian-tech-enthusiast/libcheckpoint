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
 * @file checkpoint_run.h
 * @brief The file of a run: say which run it is, begin it or go on with it, and close it.
 */

#ifndef CHECKPOINT_RUN_H
#define CHECKPOINT_RUN_H

#include <stddef.h>
#include "checkpoint_status_codes.h"

/**
 * One value that the results depend on, such as the seed. Its line in the file is "name: text".
 */
struct checkpoint_value {

  /**
   * Its name. It isn't empty, doesn't begin with a digit, and has no colon and no line break.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The value. It has no line break. A long one, such as a table of settings, is given as its
   * checksum.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * What a run does on a drive that gives no locks, such as some network drives.
 *
 * No value is 0. So a run for which nobody has decided it is refused, and no run goes without its
 * lock in silence.
 */
enum checkpoint_lock {

  /**
   * The file is refused there, with CHECKPOINT_NO_LOCKS. This is the right one for most programs.
   */
  CHECKPOINT_LOCK_NEEDED = 1,

  /**
   * The run goes on there without a lock. Two programs with the same file aren't noticed then, and
   * write over each other's parts, so that the file is mostly refused later. Where the drive has
   * locks, the file is locked as always.
   *
   * A program that wants to warn its user asks with CHECKPOINT_LOCK_NEEDED first. After
   * CHECKPOINT_NO_LOCKS, it logs the sentence of the error, and calls again with this value.
   */
  CHECKPOINT_LOCK_OPTIONAL = 2,
};

/**
 * The run that a file belongs to.
 */
struct checkpoint_run {

  /**
   * The path of the file. Its folder has to be there. The file of a new run has ".unfinished"
   * behind this path until its first lines are complete. What a stop leaves there is used again
   * by the next new run. One that belongs to another user is refused, with EPERM as the system's
   * number: its owner could read and change the run.
   *
   * @var const char *path.
   */
  const char *path;

  /**
   * Every value that the results depend on, in the order of the file. What isn't here isn't
   * compared, and a run with another value would go on with the wrong parts.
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
   * How many parts the complete run has, at least 1. Their numbers begin at 0. A run with more
   * parts can go on with the file of one with fewer. When it must not, the number belongs to the
   * values too.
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

  /**
   * Whether the run needs a lock on its file. 0 is refused.
   *
   * @var enum checkpoint_lock lock.
   */
  enum checkpoint_lock lock;
};

/**
 * The open file of a run. Its fields are for the library alone.
 */
struct checkpoint;

/**
 * Take a part that is in the file of a run that was stopped.
 *
 * @param size_t part
 *   The part's number. It is below the run's part_count, and comes once.
 * @param const char *const *cells
 *   The part's cells. They are only there during the call.
 * @param size_t cell_count
 *   How many there are, at most the run's max_cell_count.
 * @param void *context
 *   What the caller gave for it. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when it took the part. Every other status says that the cells are none that
 *   this run can have written: the file is refused with CHECKPOINT_CALLBACK_FAILED.
 */
typedef enum checkpoint_status (*checkpoint_take_function)(size_t part, const char *const *cells, size_t cell_count, void *context);

/**
 * Go on with the file of the run when it is there, and begin one otherwise. This is the start of a
 * program that can be stopped at any time.
 *
 * It does what checkpoint_resume() does, and without a file what checkpoint_create() does. It never
 * replaces a file: one of another run is refused, and stays as it was. Afterwards,
 * checkpoint_find_missing_parts() says which parts are left to calculate. In a new run, this is
 * every one.
 *
 * A program that asks its user what to do with the file of a stopped run begins with
 * checkpoint_count().
 *
 * @param const struct checkpoint_run *run
 *   The run. It isn't needed any more after the call.
 * @param checkpoint_take_function take_part
 *   Gets the cells of each part that the file has, in the order of the file. It is needed for a new
 *   run too, which the caller can't know before.
 * @param void *context
 *   Handed to it as it is. It may be NULL.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return struct checkpoint*
 *   The open file, which checkpoint_close() or checkpoint_finish() closes. NULL when it is refused,
 *   with the status of checkpoint_resume() or of checkpoint_create() in the error. It is never
 *   CHECKPOINT_ALREADY_THERE. It is CHECKPOINT_MISSING only when another program begins a run at
 *   the path and deletes it again during the call, so that a second call can work.
 */
struct checkpoint* checkpoint_open(const struct checkpoint_run *run, checkpoint_take_function take_part, void *context, struct checkpoint_error *error);

/**
 * Tell whether a run was stopped, and how many parts its file has. So a program can ask its user
 * whether to go on with it or to begin again.
 *
 * It doesn't ask which run it was: checkpoint_resume() compares the values. Nor does it ask
 * whether a program has the file open. Every file that is there counts as one of a run. It opens
 * the file to read and to write, as checkpoint_resume() does, and changes nothing.
 *
 * @param const char *path
 *   The path of the file.
 * @param size_t *part_count_out
 *   Receives the number of parts that are complete in the file. A program that was killed can
 *   leave a file with 0 parts. It receives 0 for CHECKPOINT_NO_FILE, and SIZE_MAX for
 *   CHECKPOINT_COUNT_FAILED, so that no failure looks like a file without parts.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return enum checkpoint_count_status
 *   CHECKPOINT_NO_FILE when there is no file, and CHECKPOINT_STOPPED_RUN when there is one.
 *   CHECKPOINT_COUNT_FAILED otherwise, and the status of the error is then CHECKPOINT_BAD_ARGUMENT
 *   for a pointer that is NULL, CHECKPOINT_READ_FAILED when the file can't be read and written, or
 *   is a folder, a pipe or a device, CHECKPOINT_WRONG_FORM when anything stands behind a zero byte
 *   in it, or CHECKPOINT_NO_MEMORY.
 */
enum checkpoint_count_status checkpoint_count(const char *path, size_t *part_count_out, struct checkpoint_error *error);

/**
 * Start the file of a new run. A file that is there is refused, and stays as it was:
 * checkpoint_resume() goes on with it, and checkpoint_overwrite() replaces it.
 *
 * The file gets its name when its first lines are on the disk. So a stop at any moment, also a
 * power failure, leaves no file, or one that can be read. A symbolic link that leads to no file is
 * replaced.
 *
 * A folder that the system can't write to the disk doesn't stop the run. A power failure can then
 * still take the new file away, with its parts.
 *
 * @param const struct checkpoint_run *run
 *   The run. It isn't needed any more after the call.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return struct checkpoint*
 *   The open file, which checkpoint_close() or checkpoint_finish() closes. NULL when it is
 *   refused, and the status of the error is then CHECKPOINT_ALREADY_THERE for a file that is
 *   there, CHECKPOINT_IN_USE when a program has it or is starting it, CHECKPOINT_NO_LOCKS for a
 *   drive without locks when the run needs one, CHECKPOINT_BAD_ARGUMENT for a run that no file can
 *   hold, CHECKPOINT_WRITE_FAILED when the system refuses the new file, CHECKPOINT_READ_FAILED
 *   when it can't say what stands at the path, or CHECKPOINT_NO_MEMORY.
 */
struct checkpoint* checkpoint_create(const struct checkpoint_run *run, struct checkpoint_error *error);

/**
 * Start the file of a new run, and replace the one that is there. Its parts are lost then.
 * Without an earlier file, it does what checkpoint_create() does.
 *
 * The earlier file stays as it is until the new one gets its name, with its first lines on the
 * disk. So a stop at any moment, also a power failure, leaves one of the two. The new file has the
 * permissions of the earlier one.
 *
 * A folder that the system can't write to the disk doesn't stop the run. A power failure can then
 * still bring back the earlier file in place of the new one.
 *
 * A symbolic link at the path is replaced, and the file behind it stays as it was.
 *
 * @param const struct checkpoint_run *run
 *   The run. It isn't needed any more after the call.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return struct checkpoint*
 *   The open file, which checkpoint_close() or checkpoint_finish() closes. NULL when it is
 *   refused, and an earlier file is then as it was. The status of the error is the same as for
 *   checkpoint_create(), but never CHECKPOINT_ALREADY_THERE. CHECKPOINT_READ_FAILED is also the
 *   answer for an earlier file that the program may not write, and CHECKPOINT_REPLACED says that
 *   another file took its place while it was opened, so that a second call can work.
 */
struct checkpoint* checkpoint_overwrite(const struct checkpoint_run *run, struct checkpoint_error *error);

/**
 * Go on with the file of a run that was stopped.
 *
 * The values at its top must be those of the run, in the same order. Each part must be one of the
 * run, come once, and have cells that the caller's function takes. The cells can have other forms
 * of CSV than the library writes, such as quotes that nothing asks for. Only what stands behind
 * the last line end is left out, and that part has to be calculated again. It is cut off the
 * file, so that the next part stands at the end.
 *
 * @param const struct checkpoint_run *run
 *   The run. It isn't needed any more after the call.
 * @param checkpoint_take_function take_part
 *   Gets the cells of each part, in the order of the file. When the file is refused later, it
 *   has had some of them.
 * @param void *context
 *   Handed to it as it is. It may be NULL.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return struct checkpoint*
 *   The open file, which checkpoint_close() or checkpoint_finish() closes, and
 *   checkpoint_has_part() says which parts it has. NULL when it is refused, and the file then
 *   still has every complete line. The status of the error is CHECKPOINT_MISSING without a file,
 *   CHECKPOINT_OTHER_RUN for other values, CHECKPOINT_WRONG_FORM for a line that is no part of the
 *   run, CHECKPOINT_CALLBACK_FAILED when take_part refuses a part, CHECKPOINT_IN_USE when a program
 *   has the file, CHECKPOINT_NO_LOCKS for a drive without locks when the run needs one,
 *   CHECKPOINT_REPLACED when another file took its place while it was opened, so that a second call
 *   can work, CHECKPOINT_READ_FAILED or CHECKPOINT_WRITE_FAILED when the system refuses,
 *   CHECKPOINT_BAD_ARGUMENT for a pointer that is NULL or a run that no file can hold, or
 *   CHECKPOINT_NO_MEMORY.
 */
struct checkpoint* checkpoint_resume(const struct checkpoint_run *run, checkpoint_take_function take_part, void *context, struct checkpoint_error *error);

/**
 * Close the file and keep it, so that the run can go on, and set the caller's pointer to NULL. A
 * file without a part is deleted, as checkpoint_finish() does it: there is nothing to go on with.
 *
 * @param struct checkpoint **checkpoint
 *   The address of the pointer to the open file, which is freed in every case. NULL is allowed,
 *   and so is a pointer that is NULL: nothing happens then.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when the file has every part that was given, also for NULL.
 *   CHECKPOINT_WRITE_FAILED when the file misses a part that was given, or may miss one, or when a
 *   file without a part can't be deleted. CHECKPOINT_REPLACED when the path doesn't lead to the
 *   file any more, and CHECKPOINT_READ_FAILED when the system can't say where it leads.
 */
enum checkpoint_status checkpoint_close(struct checkpoint **checkpoint, struct checkpoint_error *error);

/**
 * Close the file of a complete run, delete it, and set the caller's pointer to NULL. Call it when
 * the results of the whole run are safe somewhere else.
 *
 * A run with a part that isn't given, see checkpoint_has_part(), isn't complete. Its file is
 * closed as checkpoint_close() does it.
 *
 * When the path is a symbolic link, the link is deleted, and the file behind it stays.
 *
 * @param struct checkpoint **checkpoint
 *   The address of the pointer to the open file, which is freed in every case, also when parts
 *   are missing.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when the file is deleted. CHECKPOINT_INCOMPLETE when parts are missing: the file
 *   is kept with the parts that it has, and the reason says how many it misses. When
 *   checkpoint_close() would fail there, its answer comes, because the run can't go on as it is.
 *   CHECKPOINT_REPLACED when the path doesn't lead to the file any more, CHECKPOINT_READ_FAILED
 *   when the system can't say where it leads, CHECKPOINT_WRITE_FAILED when the file can't be
 *   deleted, and CHECKPOINT_BAD_ARGUMENT for NULL and for a pointer that is NULL: a run that was
 *   never open isn't complete.
 */
enum checkpoint_status checkpoint_finish(struct checkpoint **checkpoint, struct checkpoint_error *error);

#endif // CHECKPOINT_RUN_H
