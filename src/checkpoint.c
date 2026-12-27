/**
 * @file checkpoint.c
 * @brief Keeps the finished parts of a long calculation in a file, so that it can go on
 *   after a stop.
 */

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <allocator.h>
#include <filehelper.h>
#include <logger.h>
#include <strutils.h>
#include "../include/checkpoint.h"
#include "checkpoint_fields.h"
#include "messages.h"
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
 * Free the memory of a file. Its stream is closed already, or was never open.
 *
 * @param struct checkpoint *checkpoint
 *   The file.
 */
static void free_checkpoint(struct checkpoint *checkpoint) {
  allocator_free(checkpoint->path);
  allocator_free(checkpoint->is_given);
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
static struct checkpoint* prepare_checkpoint(const struct checkpoint_run *run) {
  struct checkpoint *checkpoint = allocator_allocate(1, sizeof(*checkpoint));
  if (checkpoint == NULL) {
    checkpoint_internal_log_reason("the memory is missing.");
    return NULL;
  }
  checkpoint->path = st_copy_string(run->path);
  checkpoint->stream = NULL;
  checkpoint->part_count = run->part_count;
  checkpoint->is_given = allocator_allocate_zeroed(run->part_count, sizeof(*checkpoint->is_given));
  checkpoint->written_count = 0;
  checkpoint->max_cell_count = run->max_cell_count;
  checkpoint->line = allocator_allocate(run->max_cell_count + 1, sizeof(*checkpoint->line));
  checkpoint->is_broken = 0;
  if (checkpoint->path == NULL || checkpoint->is_given == NULL || checkpoint->line == NULL) {
    checkpoint_internal_log_reason("the memory is missing.");
    free_checkpoint(checkpoint);
    return NULL;
  }
  return checkpoint;
}

/**
 * Count the parts in an open file.
 *
 * @param const char *path
 *   The path of the file.
 * @param size_t *part_count_out
 *   Receives the number of parts, on success only.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_STOPPED on success; otherwise CHECKPOINT_FAILURE, with the reason logged.
 */
static enum checkpoint_status count_parts_of_file(const char *path, size_t *part_count_out) {
  int error_number = 0;
  char *text = checkpoint_internal_read_lines(path, &error_number);
  if (text == NULL) {
    checkpoint_internal_log_read_error(path, error_number);
    return CHECKPOINT_FAILURE;
  }
  *part_count_out = checkpoint_internal_count_parts(text);
  allocator_free(text);
  return CHECKPOINT_STOPPED;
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
  enum checkpoint_status status = count_parts_of_file(path, part_count_out);
  (void)file_close(stream); // Nothing was written.
  return status;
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
  const char *refusal = checkpoint_internal_check_run(run);
  if (refusal != NULL) {
    checkpoint_internal_log_reason(refusal);
    return NULL;
  }
  struct checkpoint *checkpoint = prepare_checkpoint(run);
  if (checkpoint == NULL) {
    return NULL;
  }
  checkpoint->stream = start_with_first_lines(run, start_file);
  if (checkpoint->stream == NULL) {
    free_checkpoint(checkpoint);
    return NULL;
  }
  return checkpoint;
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_create(const struct checkpoint_run *run) {
  return start_run(run, checkpoint_internal_create_file);
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_overwrite(const struct checkpoint_run *run) {
  return start_run(run, checkpoint_internal_overwrite_file);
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
  const char *part_lines = checkpoint_internal_compare_values(run, text);
  if (part_lines == NULL) {
    return 1;
  }
  return checkpoint_internal_take_parts(reading, run, part_lines);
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
  char *text = checkpoint_internal_read_lines(run->path, &error_number);
  if (text == NULL) {
    checkpoint_internal_log_read_error(run->path, error_number);
    return 1;
  }
  int status = take_lines(reading, run, text);
  if (status == 0) {
    status = checkpoint_internal_cut_last_piece(stream, run->path, text);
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
static FILE* continue_run(const struct checkpoint_reading *reading, const struct checkpoint_run *run) {
  // The lock comes first: another program could add a part after the reading.
  FILE *stream = checkpoint_internal_open_stopped_file(run->path);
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
 * @param checkpoint_take_function taker
 *   Gets the cells of each part.
 * @param void *context
 *   Handed to it as it is.
 *
 * @return struct checkpoint*
 *   The open file; NULL on failure, with the reason logged.
 */
static struct checkpoint* open_and_take(const struct checkpoint_run *run, checkpoint_take_function taker, void *context) {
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
struct checkpoint* checkpoint_resume(const struct checkpoint_run *run, checkpoint_take_function taker, void *context) {
  if (taker == NULL) {
    checkpoint_internal_log_reason("checkpoint_resume() needs a function that takes the parts.");
    return NULL;
  }
  const char *refusal = checkpoint_internal_check_run(run);
  if (refusal != NULL) {
    checkpoint_internal_log_reason(refusal);
    return NULL;
  }
  return open_and_take(run, taker, context);
}

/** {@inheritdoc} */
int checkpoint_has_part(const struct checkpoint *checkpoint, size_t part) {
  if (checkpoint == NULL) {
    checkpoint_internal_log_reason("checkpoint_has_part() needs an open file.");
    return 0;
  }
  if (part >= checkpoint->part_count) {
    checkpoint_internal_log_reason("checkpoint_has_part() was asked for a part that the run doesn't have.");
    return 0;
  }
  return checkpoint->is_given[part];
}

/** {@inheritdoc} */
int checkpoint_add(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count) {
  if (checkpoint == NULL) {
    checkpoint_internal_log_reason("checkpoint_add() needs an open file.");
    return 1;
  }
  const char *refusal = checkpoint_internal_check_part(checkpoint, part, cells, cell_count);
  if (refusal != NULL) {
    checkpoint_internal_log_reason(refusal);
    return 1;
  }
  // The caller has the part, whatever becomes of its line.
  checkpoint->is_given[part] = 1;
  // The reason was logged when it broke.
  if (checkpoint->is_broken != 0) {
    return 1;
  }
  if (checkpoint_internal_write_part(checkpoint, part, cells, cell_count) != 0) {
    checkpoint_internal_log_system_error("write", checkpoint->path, errno);
    checkpoint->is_broken = 1;
    return 1;
  }
  checkpoint->written_count++;
  return 0;
}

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
    checkpoint_internal_log_about_file(checkpoint->path, "isn't the file of this run any more.");
    return 1;
  }
  checkpoint_internal_log_system_error("find", checkpoint->path, errno);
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
    checkpoint_internal_log_system_error("delete", checkpoint->path, errno);
    return 1;
  }
  return 0;
}

/**
 * Delete a file that nobody needs any more, and close it.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 *
 * @return int
 *   What delete_own_file() gives.
 */
static int delete_and_close(const struct checkpoint *checkpoint) {
  // The file goes while it is locked. After the close, it could be another program's.
  int status = delete_own_file(checkpoint);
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
 *   0 on success; 1 when a part may be lost, or the next start doesn't find the file. The
 *   reason is logged, now or when it broke.
 */
static int close_kept_file(const struct checkpoint *checkpoint) {
  int find_status = find_own_file(checkpoint);
  // The stream remembers a write that failed earlier, so the status is 1 then too.
  int close_status = file_close(checkpoint->stream);
  // The first reason is enough. For a file that broke, checkpoint_add() has said it already.
  if (close_status != 0 && find_status == 0 && checkpoint->is_broken == 0) {
    checkpoint_internal_log_system_error("write", checkpoint->path, errno);
  }
  return (find_status != 0 || close_status != 0) ? 1 : 0;
}

/**
 * Close a file, and keep it when it has a part.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 *
 * @return int
 *   What checkpoint_close() gives.
 */
static int close_file(const struct checkpoint *checkpoint) {
  if (checkpoint->written_count > 0) {
    return close_kept_file(checkpoint);
  }
  // Without a part, there is nothing to go on with. The next start would find a run that was
  // stopped, and ask what to do about it.
  int status = delete_and_close(checkpoint);
  return (status != 0 || checkpoint->is_broken != 0) ? 1 : 0;
}

/** {@inheritdoc} */
int checkpoint_close(struct checkpoint *checkpoint) {
  if (checkpoint == NULL) {
    return 0;
  }
  int status = close_file(checkpoint);
  free_checkpoint(checkpoint);
  return status;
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
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(checkpoint->path, CHECKPOINT_PATH_LENGTH);
  int length = snprintf(message, sizeof(message), "cannot finish '%s' with %zu of its %zu parts missing.", shown_path, missing_count, checkpoint->part_count);
  logger_log_formatted(LOGGER_ERROR, "checkpoint", message, length);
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
  free_checkpoint(checkpoint);
  return status;
}
