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
 * @file run_start.c
 * @brief How a run begins: count the parts of its file, start a new one, or go on with the one
 *   that was stopped. This is the place to begin to read.
 */

#include <stddef.h>
#include <stdio.h>
#include <allocator.h>
#include <filehelper.h>
#include "../include/checkpoint.h"
#include "messages.h"
#include "open_run.h"
#include "parts.h"
#include "run_file.h"
#include "run_values.h"

/**
 * Starts the file of a new run: checkpoint_internal_create_file() refuses an earlier one, and
 * checkpoint_internal_overwrite_file() replaces it.
 *
 * @param const char *path
 *   The path of the file.
 * @param const char *text
 *   Its first lines.
 *
 * @return FILE*
 *   The open and locked file; NULL on failure, with the reason logged.
 */
typedef FILE* (*start_file_function)(const char *path, const char *text);

/**
 * Count the parts in an open file.
 *
 * @param FILE *stream
 *   The open file.
 * @param const char *path
 *   Its path, for the message.
 * @param size_t *part_count_out
 *   Receives the number of parts, on success only.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_STOPPED on success; otherwise CHECKPOINT_FAILURE, with the reason logged.
 */
static enum checkpoint_status count_parts_of_file(FILE *stream, const char *path, size_t *part_count_out) {
  char *text = checkpoint_internal_read_lines(stream, path);
  if (text == NULL) {
    return CHECKPOINT_FAILURE;
  }
  *part_count_out = checkpoint_internal_count_parts(text);
  allocator_free(text);
  return CHECKPOINT_STOPPED;
}

/**
 * Start the file of a new run.
 *
 * @param const struct checkpoint_run *run
 *   The run, which was checked.
 * @param start_file_function start_file
 *   What is done with an earlier file.
 *
 * @return FILE*
 *   The open and locked file, which the caller closes; NULL on failure, with the reason
 *   logged, and an earlier file as it was.
 */
static FILE* start_with_first_lines(const struct checkpoint_run *run, start_file_function start_file) {
  char *text = checkpoint_internal_make_first_lines(run);
  if (text == NULL) {
    checkpoint_internal_log_reason("the memory is missing.");
    return NULL;
  }
  FILE *stream = start_file(run->path, text);
  allocator_free(text);
  return stream;
}

/**
 * Check a new run, get its memory, and start its file.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param start_file_function start_file
 *   What is done with an earlier file.
 *
 * @return struct checkpoint*
 *   The open file; NULL on failure, with the reason logged, and an earlier file as it was.
 */
static struct checkpoint* start_run(const struct checkpoint_run *run, start_file_function start_file) {
  if (checkpoint_internal_check_run(run) != 0) {
    return NULL;
  }
  struct checkpoint *checkpoint = checkpoint_internal_prepare_run(run);
  if (checkpoint == NULL) {
    return NULL;
  }
  checkpoint->stream = start_with_first_lines(run, start_file);
  if (checkpoint->stream == NULL) {
    checkpoint_internal_free_run(checkpoint);
    return NULL;
  }
  return checkpoint;
}

/**
 * Compare the values at the top of a file with those of the run, and read its parts.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 * @param const char *text
 *   The complete lines of the file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged.
 */
static int read_values_and_parts(const struct checkpoint_reading *reading, const char *text) {
  const char *part_lines = checkpoint_internal_compare_values(reading->run, text);
  if (part_lines == NULL) {
    return 1;
  }
  return checkpoint_internal_read_parts(reading, part_lines);
}

/**
 * Read an open file, and leave it so that the next part stands behind the last complete one.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 * @param FILE *stream
 *   The file, open and locked.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged, and every complete line still there.
 */
static int read_file(const struct checkpoint_reading *reading, FILE *stream) {
  const char *path = reading->run->path;
  char *text = checkpoint_internal_read_lines(stream, path);
  if (text == NULL) {
    return 1;
  }
  int status = read_values_and_parts(reading, text);
  if (status == 0) {
    status = checkpoint_internal_cut_last_piece(stream, path, text);
  }
  allocator_free(text);
  return status;
}

/**
 * Open the file of a run that was stopped, and read it.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 *
 * @return FILE*
 *   The open and locked file, which the caller closes; NULL on failure, with the reason
 *   logged, and every complete line still there.
 */
static FILE* open_and_read(const struct checkpoint_reading *reading) {
  // The lock comes first: another program could add a part after the reading.
  FILE *stream = checkpoint_internal_open_stopped_file(reading->run->path);
  if (stream == NULL) {
    return NULL;
  }
  if (read_file(reading, stream) != 0) {
    (void)file_close(stream); // No part was written.
    return NULL;
  }
  return stream;
}

/**
 * Get the memory for a run that was stopped, and read its file.
 *
 * @param const struct checkpoint_run *run
 *   The run, which was checked.
 * @param checkpoint_take_function take_part
 *   Gets the cells of each part.
 * @param void *context
 *   Handed to it as it is.
 *
 * @return struct checkpoint*
 *   The open run; NULL on failure, with the reason logged.
 */
static struct checkpoint* resume_run(const struct checkpoint_run *run, checkpoint_take_function take_part, void *context) {
  struct checkpoint *checkpoint = checkpoint_internal_prepare_run(run);
  if (checkpoint == NULL) {
    return NULL;
  }
  const struct checkpoint_reading reading = {.run = run, .checkpoint = checkpoint, .take_part = take_part, .context = context};
  checkpoint->stream = open_and_read(&reading);
  if (checkpoint->stream == NULL) {
    checkpoint_internal_free_run(checkpoint);
    return NULL;
  }
  return checkpoint;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_count(const char *path, size_t *part_count_out) {
  if (part_count_out != NULL) {
    *part_count_out = 0;
  }
  if (path == NULL || part_count_out == NULL) {
    checkpoint_internal_log_reason("checkpoint_count() needs a path and a place for its answer.");
    return CHECKPOINT_FAILURE;
  }

  // Opened as a run opens it that goes on: whoever can't do that learns it now.
  FILE *stream = NULL;
  if (checkpoint_internal_open_file(path, &stream) != 0) {
    return CHECKPOINT_FAILURE;
  }
  if (stream == NULL) {
    return CHECKPOINT_NONE;
  }
  enum checkpoint_status status = count_parts_of_file(stream, path, part_count_out);
  (void)file_close(stream); // Nothing was written.
  return status;
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_create(const struct checkpoint_run *run) {
  return start_run(run, checkpoint_internal_create_file);
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_overwrite(const struct checkpoint_run *run) {
  return start_run(run, checkpoint_internal_overwrite_file);
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_resume(const struct checkpoint_run *run, checkpoint_take_function take_part, void *context) {
  if (take_part == NULL) {
    checkpoint_internal_log_reason("checkpoint_resume() needs a function that takes the parts.");
    return NULL;
  }
  if (checkpoint_internal_check_run(run) != 0) {
    return NULL;
  }
  return resume_run(run, take_part, context);
}
