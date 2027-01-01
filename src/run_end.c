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
 * @file run_end.c
 * @brief How a run ends: its file is kept, so that it can go on, or deleted, because it is
 *   complete. Before that, a look whether the path still leads to the run's own file.
 */

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <file.h>
#include "../include/checkpoint_run.h"
#include "error.h"
#include "open_run.h"

/**
 * Find out whether the path of a run still leads to its file. The file has to be open, so that
 * no other one can look like it.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when it does, CHECKPOINT_REPLACED when it doesn't, or CHECKPOINT_READ_FAILED
 *   when the system can't say.
 */
static enum checkpoint_status find_own_file(const struct checkpoint *checkpoint, struct checkpoint_error *error) {
  int system_error = 0;
  enum file_place_status place = file_compare_place(checkpoint->stream, checkpoint->path, &system_error);
  if (place == FILE_SAME_PLACE) {
    return CHECKPOINT_OK;
  }

  // Somebody can have deleted the file by hand, and another run have started at its path.
  if (place == FILE_OTHER_PLACE) {
    return checkpoint_internal_refuse(error, CHECKPOINT_REPLACED, CHECKPOINT_STEP_CHECK, "isn't the file of this run any more");
  }
  enum checkpoint_status refusal = (system_error == ENOENT) ? CHECKPOINT_REPLACED : CHECKPOINT_READ_FAILED;
  return checkpoint_internal_refuse_system(error, refusal, CHECKPOINT_STEP_FIND, FILE_READ_FAILED, system_error);
}

/**
 * Delete the file at the path of a run, when it is still the run's own.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK, what find_own_file() gives, or CHECKPOINT_WRITE_FAILED.
 */
static enum checkpoint_status delete_own_file(const struct checkpoint *checkpoint, struct checkpoint_error *error) {
  enum checkpoint_status status = find_own_file(checkpoint, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  int system_error = 0;
  enum file_status file_status = file_delete(checkpoint->path, &system_error);
  if (file_status != FILE_OK) {
    return checkpoint_internal_refuse_system(error, CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_DELETE, file_status, system_error);
  }
  return CHECKPOINT_OK;
}

/**
 * Delete a file that nobody needs any more, and close it.
 *
 * @param struct checkpoint *checkpoint
 *   The open file, which has no stream afterwards.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   What delete_own_file() gives.
 */
static enum checkpoint_status delete_and_close(struct checkpoint *checkpoint, struct checkpoint_error *error) {
  // The file goes while it is locked. After the close, it could be another program's.
  enum checkpoint_status status = delete_own_file(checkpoint, error);
  (void)file_close(checkpoint->stream, NULL); // Nobody needs the parts any more.
  checkpoint->stream = NULL;
  return status;
}

/**
 * Close the file of a run that goes on later.
 *
 * @param struct checkpoint *checkpoint
 *   The open file, which has no stream afterwards.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK, what find_own_file() gives, or CHECKPOINT_WRITE_FAILED when a part may be lost.
 */
static enum checkpoint_status close_kept_file(struct checkpoint *checkpoint, struct checkpoint_error *error) {
  enum checkpoint_status status = find_own_file(checkpoint, error);
  int system_error = 0;
  enum file_status file_status = file_close(checkpoint->stream, &system_error);
  checkpoint->stream = NULL;

  // The first reason is enough. checkpoint_add() has given the one of a part that wasn't written.
  if (status != CHECKPOINT_OK) {
    return status;
  }
  if (checkpoint->write_error.status == CHECKPOINT_OK && file_status != FILE_OK) {
    return checkpoint_internal_refuse_system(error, CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_WRITE, file_status, system_error);
  }
  return checkpoint_internal_repeat_write_error(checkpoint, error);
}

/**
 * Close a file, and keep it when it has a part.
 *
 * @param struct checkpoint *checkpoint
 *   The open file, which has no stream afterwards.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   What checkpoint_close() gives.
 */
static enum checkpoint_status close_file(struct checkpoint *checkpoint, struct checkpoint_error *error) {
  if (checkpoint->written_count > 0) {
    return close_kept_file(checkpoint, error);
  }

  // Without a part, there is nothing to go on with. The next start would find a run that was
  // stopped, and ask what to do about it.
  enum checkpoint_status status = delete_and_close(checkpoint, error);
  return (status == CHECKPOINT_OK) ? checkpoint_internal_repeat_write_error(checkpoint, error) : status;
}

/**
 * Count the parts that a run still misses.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 *
 * @return size_t
 *   Their number.
 */
static size_t count_missing_parts(const struct checkpoint *checkpoint) {
  size_t missing_count = 0;
  for (size_t part = 0; part < checkpoint->part_count; part++) {
    if (!checkpoint->is_given[part]) {
      missing_count++;
    }
  }
  return missing_count;
}

/**
 * Close the file of a run that isn't complete, and say so.
 *
 * @param struct checkpoint *checkpoint
 *   The open file, which has no stream afterwards.
 * @param size_t missing_count
 *   How many parts are missing.
 * @param struct checkpoint_error *error
 *   Receives the reason. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_INCOMPLETE, or the failure of the close: the run can't go on as it is then.
 */
static enum checkpoint_status close_incomplete_file(struct checkpoint *checkpoint, size_t missing_count, struct checkpoint_error *error) {
  enum checkpoint_status status = close_file(checkpoint, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  char reason[CHECKPOINT_REASON_SIZE];
  (void)snprintf(reason, sizeof(reason), "with %zu of its %zu parts missing", missing_count, checkpoint->part_count); // It fits.
  return checkpoint_internal_refuse(error, CHECKPOINT_INCOMPLETE, CHECKPOINT_STEP_FINISH, reason);
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_close(struct checkpoint **checkpoint, struct checkpoint_error *error) {
  checkpoint_internal_clear_error(error);
  if (checkpoint == NULL || *checkpoint == NULL) {
    return CHECKPOINT_OK;
  }
  enum checkpoint_status status = close_file(*checkpoint, error);
  checkpoint_internal_free_run(checkpoint);
  return status;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_finish(struct checkpoint **checkpoint, struct checkpoint_error *error) {
  checkpoint_internal_clear_error(error);
  if (checkpoint == NULL || *checkpoint == NULL) {
    return checkpoint_internal_refuse(error, CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, "checkpoint_finish() needs an open file");
  }
  size_t missing_count = count_missing_parts(*checkpoint);
  enum checkpoint_status status = (missing_count > 0) ? close_incomplete_file(*checkpoint, missing_count, error) : delete_and_close(*checkpoint, error);
  checkpoint_internal_free_run(checkpoint);
  return status;
}
