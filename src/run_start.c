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

#include <stdint.h>
#include <stdio.h>
#include <allocator.h>
#include <file_stream.h>
#include "../include/checkpoint_run.h"
#include "error.h"
#include "open_run.h"
#include "parts.h"
#include "run_file.h"
#include "run_values.h"

/**
 * Starts the file of a new run: checkpoint_internal_create_file() refuses an earlier one, and
 * checkpoint_internal_overwrite_file() replaces it.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *text
 *   Its first lines.
 * @param FILE **stream_out
 *   Receives the open and locked file, or NULL.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for an open file.
 */
typedef enum checkpoint_status (*start_file_function)(const struct checkpoint_run *run, const char *text, FILE **stream_out, struct checkpoint_error *error);

/**
 * Open a file and count its parts.
 *
 * @param const char *path
 *   The path of the file, or NULL.
 * @param size_t *part_count_out
 *   Receives the number of parts, which is 0 without a file. After a failure it stays as it is.
 *   NULL is refused.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK, CHECKPOINT_MISSING when there is no file, or what the library can't read.
 */
static enum checkpoint_status count_parts_of_file(const char *path, size_t *part_count_out, struct checkpoint_error *error) {
  if (path == NULL || part_count_out == NULL) {
    return checkpoint_internal_refuse(error, CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, "checkpoint_count() needs a path and a place for its answer");
  }

  // Opened as a run opens it that goes on: whoever can't do that learns it now.
  FILE *stream = NULL;
  enum checkpoint_status status = checkpoint_internal_open_file(path, &stream, error);
  if (status == CHECKPOINT_MISSING) {
    *part_count_out = 0;
  }
  if (status != CHECKPOINT_OK) {
    return status;
  }
  char *text = NULL;
  status = checkpoint_internal_read_lines(stream, &text, error);
  (void)file_close(stream, NULL); // Nothing was written.
  if (status == CHECKPOINT_OK) {
    *part_count_out = checkpoint_internal_count_parts(text);
  }
  allocator_free(text);
  return status;
}

/**
 * Start the file of a new run with its first lines.
 *
 * @param const struct checkpoint_run *run
 *   The run, which was checked.
 * @param start_file_function start_file
 *   What is done with an earlier file.
 * @param FILE **stream_out
 *   Receives the open and locked file, which the caller closes. It receives NULL when the answer
 *   isn't CHECKPOINT_OK, and an earlier file is as it was then.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for an open file.
 */
static enum checkpoint_status start_with_first_lines(const struct checkpoint_run *run, start_file_function start_file, FILE **stream_out, struct checkpoint_error *error) {
  char *text = checkpoint_internal_make_first_lines(run);
  if (text == NULL) {
    return checkpoint_internal_refuse_memory(error);
  }
  enum checkpoint_status status = start_file(run, text, stream_out, error);
  allocator_free(text);
  return status;
}

/**
 * Check a new run, get its memory, and start its file.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param start_file_function start_file
 *   What is done with an earlier file.
 * @param struct checkpoint **checkpoint_out
 *   Receives the open file, or NULL. An earlier file is as it was then.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for an open file.
 */
static enum checkpoint_status start_run(const struct checkpoint_run *run, start_file_function start_file, struct checkpoint **checkpoint_out, struct checkpoint_error *error) {
  checkpoint_internal_clear_error(error);
  enum checkpoint_status status = checkpoint_internal_check_run(run, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  status = checkpoint_internal_prepare_run(run, checkpoint_out, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  status = start_with_first_lines(run, start_file, &(*checkpoint_out)->stream, error);
  if (status != CHECKPOINT_OK) {
    checkpoint_internal_free_run(checkpoint_out);
  }
  return status;
}

/**
 * Compare the values at the top of a file with those of the run, and read its parts.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 * @param const char *text
 *   The complete lines of the file.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when each line is one of this run.
 */
static enum checkpoint_status read_values_and_parts(const struct checkpoint_reading *reading, const char *text, struct checkpoint_error *error) {
  const char *part_lines = NULL;
  enum checkpoint_status status = checkpoint_internal_compare_values(reading->run, text, &part_lines, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  return checkpoint_internal_read_parts(reading, part_lines, error);
}

/**
 * Read an open file, and leave it so that the next part stands behind the last complete one.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 * @param FILE *stream
 *   The file, open and locked.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK, or the refusal, with every complete line still there.
 */
static enum checkpoint_status read_file(const struct checkpoint_reading *reading, FILE *stream, struct checkpoint_error *error) {
  char *text = NULL;
  enum checkpoint_status status = checkpoint_internal_read_lines(stream, &text, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  status = read_values_and_parts(reading, text, error);
  if (status == CHECKPOINT_OK) {
    status = checkpoint_internal_cut_last_piece(stream, text, error);
  }
  allocator_free(text);
  return status;
}

/**
 * Open the file of a run that was stopped, and read it.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go. Its open run gets the stream.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for an open and locked file. Otherwise none is open, and every complete line is
 *   still there.
 */
static enum checkpoint_status open_and_read(const struct checkpoint_reading *reading, struct checkpoint_error *error) {
  // The lock comes first: another program could add a part after the reading.
  FILE *stream = NULL;
  enum checkpoint_status status = checkpoint_internal_open_locked(reading->run, &stream, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  status = read_file(reading, stream, error);
  if (status != CHECKPOINT_OK) {
    (void)file_close(stream, NULL); // No part was written.
    return status;
  }
  reading->checkpoint->stream = stream;
  return CHECKPOINT_OK;
}

/**
 * Check a run, get its memory, and read the file that it has.
 *
 * @param struct checkpoint_reading *reading
 *   The run, and where its parts go. It receives the open run, or NULL.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for an open file.
 */
static enum checkpoint_status resume_run(struct checkpoint_reading *reading, struct checkpoint_error *error) {
  checkpoint_internal_clear_error(error);
  if (reading->take_part == NULL) {
    return checkpoint_internal_refuse(error, CHECKPOINT_BAD_ARGUMENT, CHECKPOINT_STEP_NONE, "there is no function that takes the parts");
  }
  enum checkpoint_status status = checkpoint_internal_check_run(reading->run, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  status = checkpoint_internal_prepare_run(reading->run, &reading->checkpoint, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  status = open_and_read(reading, error);
  if (status != CHECKPOINT_OK) {
    checkpoint_internal_free_run(&reading->checkpoint);
  }
  return status;
}

/** {@inheritdoc} */
enum checkpoint_count_status checkpoint_count(const char *path, size_t *part_count_out, struct checkpoint_error *error) {
  checkpoint_internal_clear_error(error);
  if (part_count_out != NULL) {
    *part_count_out = SIZE_MAX;
  }
  enum checkpoint_status status = count_parts_of_file(path, part_count_out, error);
  if (status == CHECKPOINT_MISSING) {
    checkpoint_internal_clear_error(error);
    return CHECKPOINT_NO_FILE;
  }
  return (status == CHECKPOINT_OK) ? CHECKPOINT_STOPPED_RUN : CHECKPOINT_COUNT_FAILED;
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_open(const struct checkpoint_run *run, checkpoint_take_function take_part, void *context, struct checkpoint_error *error) {
  struct checkpoint_reading reading = {.run = run, .checkpoint = NULL, .take_part = take_part, .context = context};
  enum checkpoint_status status = resume_run(&reading, error);
  if (status == CHECKPOINT_MISSING) {
    status = start_run(run, checkpoint_internal_create_file, &reading.checkpoint, error);
  }

  // Meanwhile, another program has begun the run and closed it again. So there is a file now.
  if (status == CHECKPOINT_ALREADY_THERE) {
    status = resume_run(&reading, error);
  }
  return (status == CHECKPOINT_OK) ? reading.checkpoint : NULL;
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_create(const struct checkpoint_run *run, struct checkpoint_error *error) {
  struct checkpoint *checkpoint = NULL;
  enum checkpoint_status status = start_run(run, checkpoint_internal_create_file, &checkpoint, error);
  return (status == CHECKPOINT_OK) ? checkpoint : NULL;
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_overwrite(const struct checkpoint_run *run, struct checkpoint_error *error) {
  struct checkpoint *checkpoint = NULL;
  enum checkpoint_status status = start_run(run, checkpoint_internal_overwrite_file, &checkpoint, error);
  return (status == CHECKPOINT_OK) ? checkpoint : NULL;
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_resume(const struct checkpoint_run *run, checkpoint_take_function take_part, void *context, struct checkpoint_error *error) {
  struct checkpoint_reading reading = {.run = run, .checkpoint = NULL, .take_part = take_part, .context = context};
  enum checkpoint_status status = resume_run(&reading, error);
  return (status == CHECKPOINT_OK) ? reading.checkpoint : NULL;
}
