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
 * @file open_run.h
 * @brief The open run: what the library knows about it, and its memory.
 */

#ifndef OPEN_RUN_H
#define OPEN_RUN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <threads.h>
#include "../include/checkpoint_run.h"
#include "../include/checkpoint_status_codes.h"

/**
 * The open file of a run.
 */
struct checkpoint {

  /**
   * The lock of everything below. checkpoint_add() holds it while it writes, and whoever asks for a
   * part holds it while it looks. It is a pointer, so that a question can take it from a run that
   * it doesn't change.
   *
   * @var mtx_t *lock.
   */
  mtx_t *lock;

  /**
   * The path of the file.
   *
   * @var char *path.
   */
  char *path;

  /**
   * The stream; NULL until the file is open.
   *
   * @var FILE *stream.
   */
  FILE *stream;

  /**
   * How many parts the run has.
   *
   * @var size_t part_count.
   */
  size_t part_count;

  /**
   * For each part, whether it was in the file or was given to checkpoint_add(), also when its
   * write failed.
   *
   * @var bool *is_given.
   */
  bool *is_given;

  /**
   * How many parts are in the file.
   *
   * @var size_t written_count.
   */
  size_t written_count;

  /**
   * The most cells of a part.
   *
   * @var size_t max_cell_count.
   */
  size_t max_cell_count;

  /**
   * The room for the fields of a line: the number of a part, and then its cells.
   *
   * @var const char **fields.
   */
  const char **fields;

  /**
   * Why the first part that couldn't be written wasn't. A piece of it can be at the end of the
   * file then, so no other part is written. Its status is CHECKPOINT_OK as long as each part was.
   *
   * @var struct checkpoint_error write_error.
   */
  struct checkpoint_error write_error;
};

/**
 * What the reading of a file needs: the run, and where its parts go.
 */
struct checkpoint_reading {

  /**
   * The run, as the caller gave it.
   *
   * @var const struct checkpoint_run *run.
   */
  const struct checkpoint_run *run;

  /**
   * The open run, which marks each part that was read.
   *
   * @var struct checkpoint *checkpoint.
   */
  struct checkpoint *checkpoint;

  /**
   * The caller's function, which gets the cells.
   *
   * @var checkpoint_take_function take_part.
   */
  checkpoint_take_function take_part;

  /**
   * What it gets with them.
   *
   * @var void *context.
   */
  void *context;
};

/**
 * Count the parts of a run that aren't given yet. Nobody may add one meanwhile.
 *
 * @param const struct checkpoint *checkpoint
 *   The open run.
 *
 * @return size_t
 *   Their number.
 */
size_t checkpoint_internal_count_missing_parts(const struct checkpoint *checkpoint);

/**
 * Get the memory for a run, and open nothing yet.
 *
 * @param const struct checkpoint_run *run
 *   The run, which was checked.
 * @param struct checkpoint **checkpoint_out
 *   Receives the run, which checkpoint_internal_free_run() frees, or NULL.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for a run, or CHECKPOINT_NO_MEMORY.
 */
enum checkpoint_status checkpoint_internal_prepare_run(const struct checkpoint_run *run, struct checkpoint **checkpoint_out, struct checkpoint_error *error);

/**
 * Free the memory of a run. Its file is closed already, or was never open.
 *
 * @param struct checkpoint **checkpoint
 *   The address of the pointer to the run, which is NULL after the call.
 */
void checkpoint_internal_free_run(struct checkpoint **checkpoint);

/**
 * Read the parts of a run that was stopped, and hand each one to the caller.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 * @param const char *lines
 *   The complete lines behind those of the values.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK, CHECKPOINT_WRONG_FORM for a line that is no part of the run,
 *   CHECKPOINT_CALLBACK_FAILED when the caller refuses a part, or CHECKPOINT_NO_MEMORY.
 */
enum checkpoint_status checkpoint_internal_read_parts(const struct checkpoint_reading *reading, const char *lines, struct checkpoint_error *error);

/**
 * Give the answer for the first part that couldn't be written, once more.
 *
 * @param const struct checkpoint *checkpoint
 *   The open run.
 * @param struct checkpoint_error *error
 *   Receives the reason from that time. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_WRITE_FAILED, or CHECKPOINT_OK when each part was written.
 */
enum checkpoint_status checkpoint_internal_repeat_write_error(const struct checkpoint *checkpoint, struct checkpoint_error *error);

#endif // OPEN_RUN_H
