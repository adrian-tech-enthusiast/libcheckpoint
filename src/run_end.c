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
#include <filehelper.h>
#include "../include/checkpoint.h"
#include "messages.h"
#include "open_run.h"

/**
 * Find out whether the path of a run still leads to its file. The file has to be open, so that
 * no other one can look like it.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 *
 * @return int
 *   0 when it does; otherwise 1, with the reason logged.
 */
static int find_own_file(const struct checkpoint *checkpoint) {
  errno = 0;
  if (file_is_at(checkpoint->stream, checkpoint->path)) {
    return 0;
  }

  // Somebody can have deleted the file by hand, and another run have started at its path.
  if (errno == 0) {
    checkpoint_internal_log_about_file(checkpoint->path, " isn't the file of this run any more.");
    return 1;
  }
  checkpoint_internal_log_system_error("cannot find ", checkpoint->path, errno);
  return 1;
}

/**
 * Delete the file at the path of a run, when it is still the run's own.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged.
 */
static int delete_own_file(const struct checkpoint *checkpoint) {
  if (find_own_file(checkpoint) != 0) {
    return 1;
  }
  if (file_delete(checkpoint->path) != 0) {
    checkpoint_internal_log_system_error("cannot delete ", checkpoint->path, errno);
    return 1;
  }
  return 0;
}

/**
 * Close the stream of a run.
 *
 * @param struct checkpoint *checkpoint
 *   The open file, which has no stream afterwards.
 *
 * @return int
 *   0 on success; 1 when the file may miss something, with the reason in errno.
 */
static int close_stream(struct checkpoint *checkpoint) {
  FILE *stream = checkpoint->stream;
  checkpoint->stream = NULL;
  return file_close(stream);
}

/**
 * Delete a file that nobody needs any more, and close it.
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 *
 * @return int
 *   What delete_own_file() gives.
 */
static int delete_and_close(struct checkpoint *checkpoint) {
  // The file goes while it is locked. After the close, it could be another program's.
  int status = delete_own_file(checkpoint);
  (void)close_stream(checkpoint); // Nobody needs the parts any more.
  return status;
}

/**
 * Close the file of a run that goes on later.
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 *
 * @return int
 *   0 on success; 1 when a part may be lost, or the next start doesn't find the file. The
 *   reason is logged, now or when it broke.
 */
static int close_kept_file(struct checkpoint *checkpoint) {
  int find_status = find_own_file(checkpoint);

  // The stream remembers a write that failed earlier, so the status is 1 then too.
  int close_status = close_stream(checkpoint);

  // The first reason is enough. For a file that broke, checkpoint_add() has said it already.
  if (close_status != 0 && find_status == 0 && checkpoint->is_broken == 0) {
    checkpoint_internal_log_system_error("cannot write ", checkpoint->path, errno);
  }
  return (find_status != 0 || close_status != 0) ? 1 : 0;
}

/**
 * Close a file, and keep it when it has a part.
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 *
 * @return int
 *   What checkpoint_close() gives.
 */
static int close_file(struct checkpoint *checkpoint) {
  if (checkpoint->written_count > 0) {
    return close_kept_file(checkpoint);
  }

  // Without a part, there is nothing to go on with. The next start would find a run that was
  // stopped, and ask what to do about it.
  int status = delete_and_close(checkpoint);
  return (status != 0 || checkpoint->is_broken != 0) ? 1 : 0;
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
    if (checkpoint->is_given[part] == 0) {
      missing_count++;
    }
  }
  return missing_count;
}

/**
 * Log that a run can't be finished, because parts are missing.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 * @param size_t missing_count
 *   How many are missing.
 */
static void log_missing_parts(const struct checkpoint *checkpoint, size_t missing_count) {
  char behind[CHECKPOINT_MESSAGE_SIZE];
  (void)snprintf(behind, sizeof(behind), " with %zu of its %zu parts missing.", missing_count, checkpoint->part_count); // The room fits every number.
  checkpoint_internal_log_failure("cannot finish ", checkpoint->path, behind);
}

/** {@inheritdoc} */
int checkpoint_close(struct checkpoint *checkpoint) {
  if (checkpoint == NULL) {
    return 0;
  }
  int status = close_file(checkpoint);
  checkpoint_internal_free_run(checkpoint);
  return status;
}

/** {@inheritdoc} */
int checkpoint_finish(struct checkpoint *checkpoint) {
  if (checkpoint == NULL) {
    checkpoint_internal_log_reason("checkpoint_finish() needs an open file.");
    return 1;
  }
  size_t missing_count = count_missing_parts(checkpoint);
  if (missing_count > 0) {
    log_missing_parts(checkpoint, missing_count);
    (void)checkpoint_close(checkpoint); // The answer is 1 already, and it logs what fails.
    return 1;
  }
  int status = delete_and_close(checkpoint);
  checkpoint_internal_free_run(checkpoint);
  return status;
}
