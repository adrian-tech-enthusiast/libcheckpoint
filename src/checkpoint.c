/**
 * @file checkpoint.c
 * @brief Keeps the finished parts of a long calculation in a file, so that it can go on
 *   after a stop.
 */

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <allocator.h>
#include <filehelper.h>
#include <strutils.h>
#include "../include/checkpoint.h"
#include "checkpoint_fields.h"
#include "messages.h"
#include "parts.h"
#include "run_file.h"
#include "run_values.h"

/**
 * Free the memory of a file. Its stream is closed already, or was never open.
 *
 * @param struct checkpoint *checkpoint
 *   The file.
 */
static void free_checkpoint(struct checkpoint *checkpoint) {
  allocator_free(checkpoint->path);
  allocator_free(checkpoint->is_written);
  allocator_free(checkpoint->line);
  allocator_free(checkpoint);
}

/**
 * Get the memory for a file, and open nothing yet.
 *
 * @param const struct checkpoint_run *run
 *   The run, which was checked.
 *
 * @return struct checkpoint*
 *   The file, which free_checkpoint() frees; NULL when the memory is missing, with the
 *   reason logged.
 */
static struct checkpoint *prepare_checkpoint(const struct checkpoint_run *run) {
  struct checkpoint *checkpoint = allocator_allocate(1, sizeof(*checkpoint));
  if (checkpoint == NULL) {
    checkpoint_log_reason("the memory is missing.");
    return NULL;
  }
  checkpoint->path = st_copy_string(run->path);
  checkpoint->stream = NULL;
  checkpoint->part_count = run->part_count;
  checkpoint->is_written = allocator_allocate_zeroed(run->part_count, sizeof(*checkpoint->is_written));
  checkpoint->max_cell_count = run->max_cell_count;
  checkpoint->line = allocator_allocate(run->max_cell_count + 1, sizeof(*checkpoint->line));
  checkpoint->is_broken = 0;
  if (checkpoint->path == NULL || checkpoint->is_written == NULL || checkpoint->line == NULL) {
    checkpoint_log_reason("the memory is missing.");
    free_checkpoint(checkpoint);
    return NULL;
  }
  return checkpoint;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_count(const char *path, size_t *part_count_out) {
  if (path == NULL || part_count_out == NULL) {
    checkpoint_log_reason("checkpoint_count() needs a path and a place for its answer.");
    return CHECKPOINT_FAILURE;
  }
  int error_number = 0;
  char *text = checkpoint_read_lines(path, &error_number);
  if (text == NULL && error_number == ENOENT) {
    return CHECKPOINT_NONE;
  }
  if (text == NULL) {
    checkpoint_log_read_error(path, error_number);
    return CHECKPOINT_FAILURE;
  }
  *part_count_out = checkpoint_count_parts(text);
  allocator_free(text);
  return CHECKPOINT_STOPPED;
}

/**
 * Start the file of a new run.
 *
 * @param const struct checkpoint_run *run
 *   The run, which was checked.
 *
 * @return FILE*
 *   The open and locked file, which the caller closes; NULL on failure, with the reason
 *   logged, and an earlier file as it was.
 */
static FILE *start_run(const struct checkpoint_run *run) {
  char *text = checkpoint_make_first_lines(run);
  if (text == NULL) {
    checkpoint_log_reason("the memory is missing.");
    return NULL;
  }
  FILE *stream = checkpoint_start_file(run->path, text);
  allocator_free(text);
  return stream;
}

/** {@inheritdoc} */
struct checkpoint *checkpoint_create(const struct checkpoint_run *run) {
  const char *refusal = checkpoint_check_run(run);
  if (refusal != NULL) {
    checkpoint_log_reason(refusal);
    return NULL;
  }
  struct checkpoint *checkpoint = prepare_checkpoint(run);
  if (checkpoint == NULL) {
    return NULL;
  }
  checkpoint->stream = start_run(run);
  if (checkpoint->stream == NULL) {
    free_checkpoint(checkpoint);
    return NULL;
  }
  return checkpoint;
}

/**
 * Compare the values at the top of a file with those of the run, and take its parts.
 *
 * @param const struct checkpoint_reading *reading
 *   Where the parts go.
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *text
 *   The complete lines of the file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged.
 */
static int take_lines(const struct checkpoint_reading *reading, const struct checkpoint_run *run, const char *text) {
  const char *part_lines = checkpoint_compare_values(run, text);
  if (part_lines == NULL) {
    return 1;
  }
  return checkpoint_take_parts(reading, run, part_lines);
}

/**
 * Take the parts of an open file, and leave it so that the next part stands behind the last
 * complete one.
 *
 * @param FILE *stream
 *   The file, open and locked.
 * @param const struct checkpoint_reading *reading
 *   Where the parts go.
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged, and every complete line still there.
 */
static int take_file(FILE *stream, const struct checkpoint_reading *reading, const struct checkpoint_run *run) {
  int error_number = 0;
  char *text = checkpoint_read_lines(run->path, &error_number);
  if (text == NULL) {
    checkpoint_log_read_error(run->path, error_number);
    return 1;
  }
  int status = take_lines(reading, run, text);
  if (status == 0) {
    status = checkpoint_cut_last_piece(stream, run->path, text);
  }
  allocator_free(text);
  return status;
}

/**
 * Open the file of a run that was stopped, and take its parts.
 *
 * @param const struct checkpoint_reading *reading
 *   Where the parts go.
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return FILE*
 *   The open and locked file, which the caller closes; NULL on failure, with the reason
 *   logged, and every complete line still there.
 */
static FILE *continue_run(const struct checkpoint_reading *reading, const struct checkpoint_run *run) {
  // The lock comes first: another program could add a part after the reading.
  FILE *stream = checkpoint_open_stopped_file(run->path);
  if (stream == NULL) {
    return NULL;
  }
  if (take_file(stream, reading, run) != 0) {
    (void)file_close(stream); // No part was written.
    return NULL;
  }
  return stream;
}

/**
 * Get the memory for a run that was stopped, open its file, and take its parts.
 *
 * @param const struct checkpoint_run *run
 *   The run, which was checked.
 * @param checkpoint_taker taker
 *   Gets the cells of each part.
 * @param void *context
 *   Handed to it as it is.
 *
 * @return struct checkpoint*
 *   The open file; NULL on failure, with the reason logged.
 */
static struct checkpoint *open_and_take(const struct checkpoint_run *run, checkpoint_taker taker, void *context) {
  struct checkpoint *checkpoint = prepare_checkpoint(run);
  if (checkpoint == NULL) {
    return NULL;
  }
  const struct checkpoint_reading reading = {.checkpoint = checkpoint, .taker = taker, .context = context};
  checkpoint->stream = continue_run(&reading, run);
  if (checkpoint->stream == NULL) {
    free_checkpoint(checkpoint);
    return NULL;
  }
  return checkpoint;
}

/** {@inheritdoc} */
struct checkpoint *checkpoint_resume(const struct checkpoint_run *run, checkpoint_taker taker, void *context, int *is_finished) {
  if (taker == NULL || is_finished == NULL) {
    checkpoint_log_reason("checkpoint_resume() needs a function and a place for the parts.");
    return NULL;
  }
  const char *refusal = checkpoint_check_run(run);
  if (refusal != NULL) {
    checkpoint_log_reason(refusal);
    return NULL;
  }

  // Every failure from here on leaves no part marked.
  memset(is_finished, 0, run->part_count * sizeof(*is_finished));
  struct checkpoint *checkpoint = open_and_take(run, taker, context);
  if (checkpoint == NULL) {
    return NULL;
  }
  for (size_t i = 0; i < run->part_count; i++) {
    is_finished[i] = checkpoint->is_written[i];
  }
  return checkpoint;
}

/** {@inheritdoc} */
int checkpoint_add(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count) {
  if (checkpoint == NULL) {
    checkpoint_log_reason("checkpoint_add() needs an open file.");
    return 1;
  }
  // The reason was logged when it broke.
  if (checkpoint->is_broken != 0) {
    return 1;
  }
  const char *refusal = checkpoint_check_part(checkpoint, part, cells, cell_count);
  if (refusal != NULL) {
    checkpoint_log_reason(refusal);
    return 1;
  }
  if (checkpoint_write_part(checkpoint, part, cells, cell_count) != 0) {
    checkpoint_log_system_error("write", checkpoint->path, errno);
    checkpoint->is_broken = 1;
    return 1;
  }
  checkpoint->is_written[part] = 1;
  return 0;
}

/**
 * Delete the file of a complete run, and close it.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 *
 * @return int
 *   0 when the file is gone; otherwise 1, with the reason logged.
 */
static int delete_and_close(const struct checkpoint *checkpoint) {
  // The file goes while it is locked. After the close, it could be another program's.
  int status = file_delete(checkpoint->path);
  if (status != 0) {
    checkpoint_log_system_error("delete", checkpoint->path, errno);
  }
  (void)file_close(checkpoint->stream); // Nobody needs the parts any more.
  return status;
}

/**
 * Close the file of a run that goes on later.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged: a part may be lost.
 */
static int close_kept_file(const struct checkpoint *checkpoint) {
  errno = 0;
  int status = file_close(checkpoint->stream);
  // For a file that broke, checkpoint_add() has said it already.
  if (status == 0 || checkpoint->is_broken != 0) {
    return 0;
  }
  checkpoint_log_system_error("write", checkpoint->path, errno);
  return 1;
}

/** {@inheritdoc} */
int checkpoint_close(struct checkpoint *checkpoint, int is_complete) {
  if (checkpoint == NULL) {
    return 0;
  }
  int status = (is_complete != 0) ? delete_and_close(checkpoint) : close_kept_file(checkpoint);
  free_checkpoint(checkpoint);
  return status;
}
