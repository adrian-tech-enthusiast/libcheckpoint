/**
 * @file checkpoint.c
 * @brief Keeps the finished parts of a long calculation in a file, so that it can go on
 *   after a stop.
 */

/**
 * For fileno() and fstat(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <allocator.h>
#include <csv.h>
#include <filehelper.h>
#include <logger.h>
#include <strutils.h>
#include "../include/checkpoint.h"

/**
 * What the path of a file that isn't complete yet has at its end.
 */
#define CHECKPOINT_NEW_ENDING ".new"

/**
 * What stands between the name of a value and its text.
 */
#define CHECKPOINT_SEPARATOR ": "

/**
 * The room for a message, and the most characters in one of a path, of a value's name or
 * text, and of a reason that the system gave.
 */
#define CHECKPOINT_MESSAGE_SIZE 1024
#define CHECKPOINT_PATH_LENGTH 450
#define CHECKPOINT_NAME_LENGTH 60
#define CHECKPOINT_TEXT_LENGTH 160
#define CHECKPOINT_REASON_SIZE 128

/**
 * The room for the number of a part: a size_t of 64 bits has at most 20 digits.
 */
#define CHECKPOINT_NUMBER_SIZE 24

/**
 * The open file of a run.
 */
struct checkpoint {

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
   * For each part, 1 when it is in the file.
   *
   * @var unsigned char *is_written.
   */
  unsigned char *is_written;

  /**
   * The most cells of a part.
   *
   * @var size_t max_cell_count.
   */
  size_t max_cell_count;

  /**
   * The room for a line: the number of the part, and then its cells.
   *
   * @var const char **line.
   */
  const char **line;

  /**
   * 1 when a part couldn't be written. A piece of it can be at the end of the file.
   *
   * @var int is_broken.
   */
  int is_broken;
};

/**
 * Where the parts of a file go while it is read.
 */
struct checkpoint_reading {

  /**
   * The open file, for the numbers of its run.
   *
   * @var struct checkpoint *checkpoint.
   */
  struct checkpoint *checkpoint;

  /**
   * The caller's function, which gets the cells.
   *
   * @var checkpoint_taker taker.
   */
  checkpoint_taker taker;

  /**
   * What it gets with them.
   *
   * @var void *context.
   */
  void *context;
};

/**
 * Log a reason that is a text of its own.
 *
 * @param const char *reason
 *   The reason.
 */
static void log_reason(const char *reason) {
  logger_log(LOGGER_ERROR, "checkpoint", reason, 0);
}

/**
 * Log what failed with a file, and why.
 *
 * @param const char *action
 *   What failed, such as "read".
 * @param const char *path
 *   The path of the file.
 * @param int error_number
 *   The value of errno after the failure.
 */
static void log_system_error(const char *action, const char *path, int error_number) {
  char reason[CHECKPOINT_REASON_SIZE] = "";
  errno = error_number;
  (void)file_error_text(NULL, reason, sizeof(reason)); // A reason that is cut off still helps.
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(path, CHECKPOINT_PATH_LENGTH);
  int length = snprintf(message, sizeof(message), "cannot %s '%s': %s.", action, shown_path, reason);
  logger_log(LOGGER_ERROR, "checkpoint", message, length);
}

/**
 * Tell why a value can't stand in the file.
 *
 * @param const struct checkpoint_value *value
 *   The value.
 *
 * @return const char*
 *   The reason; NULL when the value is right.
 */
static const char *check_value(const struct checkpoint_value *value) {
  if ((value->name == NULL) || (value->text == NULL)) {
    return "a value of the run has no name or no text.";
  }
  int begins_with_digit = (value->name[0] >= '0') && (value->name[0] <= '9');
  if ((value->name[0] == '\0') || (begins_with_digit != 0)) {
    return "the name of a value is empty or begins with a digit.";
  }
  const char *wrong_character = strpbrk(value->name, ":\n");
  const char *line_break = strchr(value->text, '\n');
  if ((wrong_character != NULL) || (line_break != NULL)) {
    return "a value has a line break, or a colon in its name.";
  }
  return NULL;
}

/**
 * Tell why a run is refused.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return const char*
 *   The reason; NULL when the run is right.
 */
static const char *check_run(const struct checkpoint_run *run) {
  if ((run == NULL) || (run->path == NULL)) {
    return "there is no run, or it has no path.";
  }
  if ((run->values == NULL) || (run->value_count == 0)) {
    return "the run has no value that tells it from another one.";
  }
  if (run->part_count == 0) {
    return "the run has no parts.";
  }
  if (run->max_cell_count == SIZE_MAX) {
    return "a part has more cells than fit into the memory.";
  }
  for (size_t i = 0; i < run->value_count; i++) {
    const char *reason = check_value(&run->values[i]);
    if (reason != NULL) {
      return reason;
    }
  }
  return NULL;
}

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
 * Make the path that a file has until its first lines are complete.
 *
 * @param const char *path
 *   The path of the file.
 *
 * @return char*
 *   The path with CHECKPOINT_NEW_ENDING, which the caller frees; NULL when the memory is
 *   missing.
 */
static char *make_new_path(const char *path) {
  size_t length = strlen(path);
  char *new_path = allocator_allocate(length + sizeof(CHECKPOINT_NEW_ENDING), 1);
  if (new_path != NULL) {
    memcpy(new_path, path, length);
    memcpy(&new_path[length], CHECKPOINT_NEW_ENDING, sizeof(CHECKPOINT_NEW_ENDING));
  }
  return new_path;
}

/**
 * Get the memory for a file, and open nothing yet.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return struct checkpoint*
 *   The file, which free_checkpoint() frees; NULL when the run is refused or the memory
 *   is missing, with the reason logged.
 */
static struct checkpoint *prepare_checkpoint(const struct checkpoint_run *run) {
  const char *refusal = check_run(run);
  if (refusal != NULL) {
    log_reason(refusal);
    return NULL;
  }
  struct checkpoint *checkpoint = allocator_allocate(1, sizeof(*checkpoint));
  if (checkpoint == NULL) {
    log_reason("the memory is missing.");
    return NULL;
  }
  checkpoint->path = st_copy_string(run->path);
  checkpoint->stream = NULL;
  checkpoint->part_count = run->part_count;
  checkpoint->is_written = allocator_allocate_zeroed(run->part_count, sizeof(*checkpoint->is_written));
  checkpoint->max_cell_count = run->max_cell_count;
  checkpoint->line = allocator_allocate(run->max_cell_count + 1, sizeof(*checkpoint->line));
  checkpoint->is_broken = 0;
  if ((checkpoint->path == NULL) || (checkpoint->is_written == NULL) || (checkpoint->line == NULL)) {
    log_reason("the memory is missing.");
    free_checkpoint(checkpoint);
    return NULL;
  }
  return checkpoint;
}

/**
 * Tell whether a path still leads to an open file. Another program can have deleted the
 * file, or put a new one in its place.
 *
 * @param const char *path
 *   The path.
 * @param FILE *stream
 *   The open file.
 *
 * @return int
 *   1 when it does; otherwise 0.
 */
static int leads_to_file(const char *path, FILE *stream) {
  struct stat named_file = {.st_ino = 0};
  struct stat open_file = {.st_ino = 0};
  int descriptor = fileno(stream);
  (void)fstat(descriptor, &open_file); // It can't fail for an open file.
  int status = stat(path, &named_file);
  return (status == 0) && (named_file.st_dev == open_file.st_dev) && (named_file.st_ino == open_file.st_ino);
}

/**
 * Lock a file that was opened by its path, so that no other program can use it until it
 * is closed.
 *
 * @param FILE *stream
 *   The open file.
 * @param const char *opened_path
 *   The path by which it was opened.
 * @param const char *run_path
 *   The path of the run's file, for the message.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged. The file stays open.
 */
static int lock_file(FILE *stream, const char *opened_path, const char *run_path) {
  int lock_status = file_lock(stream);
  if ((lock_status != 0) && (errno != EWOULDBLOCK)) {
    log_system_error("lock", opened_path, errno);
    return 1;
  }

  // Between the opening and the lock, another program can have finished with the file and
  // taken it away. Its lock is gone then, but this isn't the run's file any more.
  int is_free = (lock_status == 0) && (leads_to_file(opened_path, stream) != 0);
  if (is_free == 0) {
    char message[CHECKPOINT_MESSAGE_SIZE];
    const char *shown_path = st_text_end(run_path, CHECKPOINT_PATH_LENGTH);
    int length = snprintf(message, sizeof(message), "'%s' is in use by another program.", shown_path);
    logger_log(LOGGER_ERROR, "checkpoint", message, length);
    return 1;
  }
  return 0;
}

/**
 * Open and lock the file that gets the first lines of a new run. Only one program at a time
 * can have it, so no other new run can begin before this one has its name.
 *
 * @param const char *new_path
 *   The path of the new file.
 * @param const char *path
 *   The path that it gets later.
 *
 * @return FILE*
 *   The open file, which the caller closes. It can hold the lines of a start that was
 *   stopped. NULL when it can't be opened or another program has it, with the reason logged.
 */
static FILE *open_new_file(const char *new_path, const char *path) {
  FILE *stream = file_create(new_path);
  if ((stream == NULL) && (errno == EEXIST)) {
    // Nothing is cut off before the lock is there: another program can be writing this file.
    stream = file_update(new_path);
  }
  if (stream == NULL) {
    log_system_error("write", new_path, errno);
    return NULL;
  }
  int lock_status = lock_file(stream, new_path, path);
  if (lock_status != 0) {
    (void)file_close(stream); // Nothing was written.
    return NULL;
  }
  return stream;
}

/**
 * Open and lock the earlier file that a new one replaces, so that no program goes on with it.
 *
 * @param const char *path
 *   The path of the file.
 * @param FILE **stream_out
 *   Receives the open file, which the caller closes; NULL when there is no earlier file, and
 *   after a failure.
 *
 * @return int
 *   0 on success, also without an earlier file; otherwise 1, with the reason logged.
 */
static int lock_earlier_file(const char *path, FILE **stream_out) {
  *stream_out = NULL;
  FILE *stream = file_update(path);
  if (stream == NULL) {
    if (errno == ENOENT) {
      return 0;
    }
    log_system_error("write", path, errno);
    return 1;
  }
  int lock_status = lock_file(stream, path, path);
  if (lock_status != 0) {
    (void)file_close(stream); // Nothing was written.
    return 1;
  }
  *stream_out = stream;
  return 0;
}

/**
 * Write the first lines of a new file.
 *
 * @param FILE *stream
 *   The open file, at its start.
 * @param const char *path
 *   Its path, for the message.
 * @param const char *text
 *   The lines.
 *
 * @return int
 *   0 when the file holds these lines and nothing else; otherwise 1, with the reason logged.
 */
static int write_first_lines(FILE *stream, const char *path, const char *text) {
  size_t length = strlen(text);
  errno = 0;
  size_t written_length = fwrite(text, 1, length, stream);
  int status = (written_length == length) ? fflush(stream) : 1;
  if (status == 0) {
    // A start that was stopped can have left longer lines.
    status = file_cut(stream, length);
  }
  if (status != 0) {
    log_system_error("write", path, errno);
    return 1;
  }
  return 0;
}

/**
 * Write the first lines of a new file, and then give it its name. No other program can have
 * the earlier file meanwhile, and the new one is locked already.
 *
 * @param FILE *stream
 *   The new file, open and locked.
 * @param const char *new_path
 *   Its path.
 * @param const char *path
 *   The path that it gets.
 * @param const char *text
 *   The lines.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged, and the earlier file as it was.
 */
static int replace_file(FILE *stream, const char *new_path, const char *path, const char *text) {
  FILE *earlier_stream = NULL;
  int status = lock_earlier_file(path, &earlier_stream);
  if (status == 0) {
    status = write_first_lines(stream, new_path, text);
  }
  if (status == 0) {
    status = rename(new_path, path);
    if (status != 0) {
      log_system_error("write", path, errno);
    }
  }
  if (earlier_stream != NULL) {
    (void)file_close(earlier_stream); // Nothing was written to it.
  }
  return (status == 0) ? 0 : 1;
}

/**
 * Write the first lines of a file under another name, and then give it its own: the file
 * that is there stays complete until the new one is.
 *
 * @param struct checkpoint *checkpoint
 *   The file. Its stream is open and locked afterwards.
 * @param const char *text
 *   The lines.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged, no new file left, and the earlier
 *   one as it was.
 */
static int start_file(struct checkpoint *checkpoint, const char *text) {
  char *new_path = make_new_path(checkpoint->path);
  if (new_path == NULL) {
    log_reason("the memory is missing.");
    return 1;
  }
  FILE *stream = open_new_file(new_path, checkpoint->path);
  int status = (stream == NULL) ? 1 : 0;
  if (status == 0) {
    status = replace_file(stream, new_path, checkpoint->path, text);
    if (status != 0) {
      // While it is locked, it can't be the file of another program.
      (void)file_delete(new_path); // The next start writes it anew.
      (void)file_close(stream); // The file is gone, so nothing can be lost.
    }
  }
  allocator_free(new_path);
  if (status != 0) {
    return 1;
  }
  checkpoint->stream = stream;
  return 0;
}

/**
 * Make the lines at the top of a file.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return char*
 *   The lines, which the caller frees; NULL when the memory is missing.
 */
static char *make_first_lines(const struct checkpoint_run *run) {
  size_t size = 1;
  for (size_t i = 0; i < run->value_count; i++) {
    size += strlen(run->values[i].name) + strlen(CHECKPOINT_SEPARATOR) + strlen(run->values[i].text) + 1;
  }
  char *text = allocator_allocate(size, 1);
  if (text == NULL) {
    return NULL;
  }
  text[0] = '\0';
  size_t length = 0;
  for (size_t i = 0; i < run->value_count; i++) {
    // The room was counted for exactly these lines.
    int line_length = snprintf(&text[length], size - length, "%s" CHECKPOINT_SEPARATOR "%s\n", run->values[i].name, run->values[i].text);
    length += (size_t)line_length;
  }
  return text;
}

/**
 * Read a file up to its last line end: what follows was cut off when the run was stopped.
 * After a power failure, the file can be longer than what reached the disk, and the rest
 * reads as zero bytes. They belong to what was cut off.
 *
 * @param const char *path
 *   The path of the file.
 * @param int *error_number_out
 *   Receives the value of errno when the file can't be read, and otherwise 0.
 *
 * @return char*
 *   The complete lines, which the caller frees; NULL when the file can't be read, or when
 *   anything else stands behind a zero byte. Nothing is logged.
 */
static char *read_complete_lines(const char *path, int *error_number_out) {
  size_t length = 0;
  *error_number_out = 0;
  char *text = file_read(path, &length);
  if (text == NULL) {
    *error_number_out = errno;
    return NULL;
  }
  while ((length > 0) && (text[length - 1] == '\0')) {
    length--;
  }

  // Any other zero byte would hide what stands behind it.
  size_t text_length = strlen(text);
  if (text_length != length) {
    allocator_free(text);
    return NULL;
  }
  char *last_line_end = strrchr(text, '\n');
  char *text_end = (last_line_end == NULL) ? text : &last_line_end[1];
  text_end[0] = '\0';
  return text;
}

/**
 * Log why read_complete_lines() gave nothing.
 *
 * @param const char *path
 *   The path of the file.
 * @param int error_number
 *   What it gave.
 */
static void log_read_error(const char *path, int error_number) {
  if (error_number != 0) {
    log_system_error("read", path, error_number);
    return;
  }
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(path, CHECKPOINT_PATH_LENGTH);
  int length = snprintf(message, sizeof(message), "'%s' isn't the file of a run: it has a zero byte.", shown_path);
  logger_log(LOGGER_ERROR, "checkpoint", message, length);
}

/**
 * Compare a line at the top of a file with a value of the run.
 *
 * @param const struct checkpoint_value *value
 *   The value.
 * @param const char *line
 *   The line, and everything behind it.
 * @param const char *path
 *   The path of the file, for the message.
 *
 * @return int
 *   0 when they are the same; otherwise 1, with the difference logged.
 */
static int compare_value(const struct checkpoint_value *value, const char *line, const char *path) {
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(path, CHECKPOINT_PATH_LENGTH);
  size_t name_length = strlen(value->name);
  size_t separator_length = strlen(CHECKPOINT_SEPARATOR);
  int has_name = (strncmp(line, value->name, name_length) == 0);
  if ((has_name == 0) || (strncmp(&line[name_length], CHECKPOINT_SEPARATOR, separator_length) != 0)) {
    int length = snprintf(message, sizeof(message), "'%s' is from another run: it has no value '%.*s' at this place.", shown_path, CHECKPOINT_NAME_LENGTH, value->name);
    logger_log(LOGGER_ERROR, "checkpoint", message, length);
    return 1;
  }
  const char *text = &line[name_length + separator_length];
  size_t text_length = strcspn(text, "\n");
  size_t expected_length = strlen(value->text);
  if ((text_length == expected_length) && (strncmp(text, value->text, text_length) == 0)) {
    return 0;
  }
  int shown_length = (text_length < CHECKPOINT_TEXT_LENGTH) ? (int)text_length : CHECKPOINT_TEXT_LENGTH;
  int length = snprintf(message, sizeof(message), "'%s' is from another run: its '%.*s' is '%.*s', and not '%.*s'.", shown_path, CHECKPOINT_NAME_LENGTH, value->name, shown_length, text, CHECKPOINT_TEXT_LENGTH, value->text);
  logger_log(LOGGER_ERROR, "checkpoint", message, length);
  return 1;
}

/**
 * Take a part from its line in the file.
 *
 * @param const struct checkpoint_reading *reading
 *   Where the part goes.
 * @param const struct csv_record *record
 *   The line's cells; NULL when it couldn't be read.
 *
 * @return const char*
 *   NULL on success; otherwise what is wrong with the line, for a message.
 */
static const char *take_part(const struct checkpoint_reading *reading, const struct csv_record *record) {
  struct checkpoint *checkpoint = reading->checkpoint;
  if (record == NULL) {
    return "isn't one of comma-separated values, or the memory is missing";
  }
  size_t part = 0;
  int has_number = (record->field_count > 0) && (st_parse_size(record->fields[0], record->lengths[0], &part) == 0);
  if (has_number == 0) {
    return "doesn't begin with the number of a part";
  }
  if (part >= checkpoint->part_count) {
    return "has a part that the run doesn't have";
  }
  if (checkpoint->is_written[part] != 0) {
    return "has a part for the second time";
  }
  size_t cell_count = record->field_count - 1;
  if (cell_count > checkpoint->max_cell_count) {
    return "has more cells than a part of the run";
  }
  int take_status = reading->taker(part, &record->fields[1], cell_count, reading->context);
  if (take_status != 0) {
    return "has cells that the run can't have written";
  }
  checkpoint->is_written[part] = 1;
  return NULL;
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
  const char *line = text;
  for (size_t i = 0; i < run->value_count; i++) {
    int compare_status = compare_value(&run->values[i], line, run->path);
    if (compare_status != 0) {
      return 1;
    }
    line = &line[strcspn(line, "\n") + 1];
  }
  size_t line_number = run->value_count;
  while (line[0] != '\0') {
    line_number++;
    size_t length = strcspn(line, "\n");
    struct csv_record *record = csv_parse_record(line, length, NULL);
    const char *wrong_thing = take_part(reading, record);
    csv_record_destroy(record);
    if (wrong_thing != NULL) {
      char message[CHECKPOINT_MESSAGE_SIZE];
      const char *shown_path = st_text_end(run->path, CHECKPOINT_PATH_LENGTH);
      int message_length = snprintf(message, sizeof(message), "cannot go on with '%s': its line %zu %s.", shown_path, line_number, wrong_thing);
      logger_log(LOGGER_ERROR, "checkpoint", message, message_length);
      return 1;
    }
    line = &line[length + 1];
  }
  return 0;
}

/**
 * Go to a place in the file of a run that was stopped.
 *
 * @param FILE *stream
 *   The open file.
 * @param size_t length
 *   How many bytes stand in front of the place.
 * @param const char *path
 *   The path of the file, for the message.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged.
 */
static int go_to_place(FILE *stream, size_t length, const char *path) {
  // These bytes are in the memory, and no block there is longer than a long can say.
  int status = fseek(stream, (long)length, SEEK_SET);
  if (status != 0) {
    log_system_error("write", path, errno);
    return 1;
  }
  return 0;
}

/**
 * Open and lock the file of a run that was stopped. Nothing is written.
 *
 * @param const char *path
 *   The path of the file.
 *
 * @return FILE*
 *   The open file, which the caller closes; NULL on failure, with the reason logged.
 */
static FILE *open_stopped_file(const char *path) {
  FILE *stream = file_update(path);
  if (stream == NULL) {
    log_system_error("open", path, errno);
    return NULL;
  }
  int status = lock_file(stream, path, path);
  if (status == 0) {
    // A pipe has no place to go to. Reading it would never end, because this stream could
    // still write into it.
    status = go_to_place(stream, 0, path);
  }
  if (status != 0) {
    (void)file_close(stream); // Nothing was written.
    return NULL;
  }
  return stream;
}

/**
 * Take the parts of a run that was stopped, and leave its file open, so that the next part
 * stands behind the last complete one. Nothing is written yet.
 *
 * A piece that was cut off stays until new lines take its place. What is left of it behind
 * them has no line end, so it is left out the next time too.
 *
 * @param const struct checkpoint_reading *reading
 *   Where the parts go. The stream of its file is open and locked afterwards.
 * @param const struct checkpoint_run *run
 *   The run.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged, and the file as it was.
 */
static int continue_file(const struct checkpoint_reading *reading, const struct checkpoint_run *run) {
  // The lock comes first: another program could add a part after the reading.
  FILE *stream = open_stopped_file(run->path);
  if (stream == NULL) {
    return 1;
  }
  int error_number = 0;
  int status = 1;
  char *text = read_complete_lines(run->path, &error_number);
  if (text == NULL) {
    log_read_error(run->path, error_number);
  } else {
    status = take_lines(reading, run, text);
  }
  if (status == 0) {
    size_t length = strlen(text);
    status = go_to_place(stream, length, run->path);
  }
  allocator_free(text);
  if (status != 0) {
    (void)file_close(stream); // Nothing was written.
    return 1;
  }
  reading->checkpoint->stream = stream;
  return 0;
}

/**
 * Tell why a part can't be added.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part
 *   The number of the part.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 *
 * @return const char*
 *   The reason; NULL when the part is right.
 */
static const char *check_part(const struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count) {
  if (part >= checkpoint->part_count) {
    return "the run doesn't have the part that was added.";
  }
  if (checkpoint->is_written[part] != 0) {
    return "a part was added for the second time.";
  }
  if (cell_count > checkpoint->max_cell_count) {
    return "a part has more cells than the run allows.";
  }
  if ((cells == NULL) && (cell_count > 0)) {
    return "a part has no cells, but a number of them.";
  }
  for (size_t i = 0; i < cell_count; i++) {
    if (cells[i] == NULL) {
      return "a cell of a part is missing.";
    }
    const char *line_break = strchr(cells[i], '\n');
    if (line_break != NULL) {
      return "a cell of a part has a line break.";
    }
  }
  return NULL;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_count(const char *path, size_t *part_count_out) {
  if ((path == NULL) || (part_count_out == NULL)) {
    log_reason("checkpoint_count() needs a path and a place for its answer.");
    return CHECKPOINT_FAILURE;
  }
  int error_number = 0;
  char *text = read_complete_lines(path, &error_number);
  if (text == NULL) {
    if (error_number == ENOENT) {
      return CHECKPOINT_NONE;
    }
    log_read_error(path, error_number);
    return CHECKPOINT_FAILURE;
  }

  // The line of a part begins with a digit, and that of a value doesn't.
  size_t count = 0;
  const char *line = text;
  while (line[0] != '\0') {
    if ((line[0] >= '0') && (line[0] <= '9')) {
      count++;
    }
    line = &line[strcspn(line, "\n") + 1];
  }
  allocator_free(text);
  *part_count_out = count;
  return CHECKPOINT_STOPPED;
}

/** {@inheritdoc} */
struct checkpoint *checkpoint_create(const struct checkpoint_run *run) {
  struct checkpoint *checkpoint = prepare_checkpoint(run);
  if (checkpoint == NULL) {
    return NULL;
  }
  char *text = make_first_lines(run);
  if (text == NULL) {
    log_reason("the memory is missing.");
    free_checkpoint(checkpoint);
    return NULL;
  }
  int start_status = start_file(checkpoint, text);
  allocator_free(text);
  if (start_status != 0) {
    free_checkpoint(checkpoint);
    return NULL;
  }
  return checkpoint;
}

/** {@inheritdoc} */
struct checkpoint *checkpoint_resume(const struct checkpoint_run *run, checkpoint_taker taker, void *context, int *is_finished) {
  if ((taker == NULL) || (is_finished == NULL)) {
    log_reason("checkpoint_resume() needs a function and a place for the parts.");
    return NULL;
  }
  const char *refusal = check_run(run);
  if (refusal != NULL) {
    log_reason(refusal);
    return NULL;
  }
  for (size_t i = 0; i < run->part_count; i++) {
    is_finished[i] = 0;
  }
  struct checkpoint *checkpoint = prepare_checkpoint(run);
  if (checkpoint == NULL) {
    return NULL;
  }
  const struct checkpoint_reading reading = {.checkpoint = checkpoint, .taker = taker, .context = context};
  int status = continue_file(&reading, run);
  if (status != 0) {
    free_checkpoint(checkpoint);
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
    log_reason("checkpoint_add() needs an open file.");
    return 1;
  }
  if (checkpoint->is_broken != 0) {
    return 1;
  }
  const char *refusal = check_part(checkpoint, part, cells, cell_count);
  if (refusal != NULL) {
    log_reason(refusal);
    return 1;
  }
  char number[CHECKPOINT_NUMBER_SIZE];
  (void)snprintf(number, sizeof(number), "%zu", part); // The room fits every number.
  checkpoint->line[0] = number;
  for (size_t i = 0; i < cell_count; i++) {
    checkpoint->line[i + 1] = cells[i];
  }
  errno = 0;
  int status = csv_write_record(checkpoint->stream, NULL, checkpoint->line, cell_count + 1);
  if (status == 0) {
    status = fflush(checkpoint->stream);
  }
  if (status != 0) {
    log_system_error("write", checkpoint->path, errno);
    checkpoint->is_broken = 1;
    return 1;
  }
  checkpoint->is_written[part] = 1;
  return 0;
}

/** {@inheritdoc} */
int checkpoint_close(struct checkpoint *checkpoint, int is_complete) {
  if (checkpoint == NULL) {
    return 0;
  }
  int status = 0;
  if (is_complete != 0) {
    // The file goes while it is locked. After the close, it could be another program's.
    status = file_delete(checkpoint->path);
    if (status != 0) {
      log_system_error("delete", checkpoint->path, errno);
    }
    (void)file_close(checkpoint->stream); // Nobody needs the parts any more.
  } else {
    errno = 0;
    int close_status = file_close(checkpoint->stream);
    if ((close_status != 0) && (checkpoint->is_broken == 0)) {
      log_system_error("write", checkpoint->path, errno);
      status = 1;
    }
  }
  free_checkpoint(checkpoint);
  return status;
}
