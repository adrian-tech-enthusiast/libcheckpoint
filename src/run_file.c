/**
 * @file run_file.c
 * @brief Start, open, read and cut the file of a run, so that only one program has it.
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <allocator.h>
#include <filehelper.h>
#include "messages.h"
#include "run_file.h"

/**
 * What the path of a file that isn't complete yet has at its end.
 */
#define CHECKPOINT_NEW_ENDING ".new"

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
  if (new_path == NULL) {
    return NULL;
  }
  memcpy(new_path, path, length);
  memcpy(&new_path[length], CHECKPOINT_NEW_ENDING, sizeof(CHECKPOINT_NEW_ENDING));
  return new_path;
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
  if (lock_status != 0 && errno != EWOULDBLOCK) {
    checkpoint_log_system_error("lock", opened_path, errno);
    return 1;
  }

  // Between the opening and the lock, another program can have finished with the file and
  // taken it away. Its lock is gone then, but this isn't the run's file any more.
  if (lock_status != 0 || file_is_at(stream, opened_path) == 0) {
    checkpoint_log_about_file(run_path, "is in use by another program.");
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
  if (stream == NULL && errno == EEXIST) {
    // Nothing is cut off before the lock is there: another program can be writing this file.
    stream = file_update(new_path);
  }
  if (stream == NULL) {
    checkpoint_log_system_error("write", new_path, errno);
    return NULL;
  }
  if (lock_file(stream, new_path, path) != 0) {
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
  if (stream == NULL && errno == ENOENT) {
    return 0;
  }
  if (stream == NULL) {
    checkpoint_log_system_error("write", path, errno);
    return 1;
  }
  if (lock_file(stream, path, path) != 0) {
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
  int is_written = fwrite(text, 1, length, stream) == length && fflush(stream) == 0;
  // A start that was stopped can have left longer lines, so the file is cut behind these.
  int status = (is_written != 0) ? file_cut(stream, length) : 1;
  if (status != 0) {
    checkpoint_log_system_error("write", path, errno);
    return 1;
  }
  return 0;
}

/**
 * Write the first lines of a new file, and then give it its name.
 *
 * @param FILE *stream
 *   The new file, open and locked.
 * @param const char *new_path
 *   Its path.
 * @param const char *path
 *   The path that it gets. No other program can have an earlier file there meanwhile.
 * @param const char *text
 *   The lines.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged, and the earlier file as it was.
 */
static int write_and_name(FILE *stream, const char *new_path, const char *path, const char *text) {
  if (write_first_lines(stream, new_path, text) != 0) {
    return 1;
  }
  if (rename(new_path, path) != 0) {
    checkpoint_log_system_error("write", path, errno);
    return 1;
  }
  return 0;
}

/**
 * Put a new file in the place of an earlier one, if there is one.
 *
 * @param FILE *stream
 *   The new file, open and locked.
 * @param const char *new_path
 *   Its path.
 * @param const char *path
 *   The path that it gets.
 * @param const char *text
 *   Its first lines.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged, and the earlier file as it was.
 */
static int replace_file(FILE *stream, const char *new_path, const char *path, const char *text) {
  FILE *earlier_stream = NULL;
  if (lock_earlier_file(path, &earlier_stream) != 0) {
    return 1;
  }
  int status = write_and_name(stream, new_path, path, text);
  if (earlier_stream != NULL) {
    (void)file_close(earlier_stream); // Nothing was written to it.
  }
  return status;
}

/**
 * Start a file under its new path, and give it its own.
 *
 * @param const char *new_path
 *   The new path.
 * @param const char *path
 *   The path that it gets.
 * @param const char *text
 *   Its first lines.
 *
 * @return FILE*
 *   The open and locked file; NULL on failure, as checkpoint_start_file() says.
 */
static FILE *start_at_new_path(const char *new_path, const char *path, const char *text) {
  FILE *stream = open_new_file(new_path, path);
  if (stream == NULL) {
    return NULL;
  }
  if (replace_file(stream, new_path, path, text) == 0) {
    return stream;
  }
  // While it is locked, it can't be the file of another program.
  (void)file_delete(new_path); // The next start writes it anew.
  (void)file_close(stream);    // The file is gone, so nothing can be lost.
  return NULL;
}

/** {@inheritdoc} */
FILE *checkpoint_start_file(const char *path, const char *text) {
  char *new_path = make_new_path(path);
  if (new_path == NULL) {
    checkpoint_log_reason("the memory is missing.");
    return NULL;
  }
  FILE *stream = start_at_new_path(new_path, path, text);
  allocator_free(new_path);
  return stream;
}

/** {@inheritdoc} */
FILE *checkpoint_open_stopped_file(const char *path) {
  FILE *stream = file_update(path);
  if (stream == NULL) {
    checkpoint_log_system_error("open", path, errno);
    return NULL;
  }
  if (lock_file(stream, path, path) != 0) {
    (void)file_close(stream); // Nothing was written.
    return NULL;
  }
  // A pipe has no place to go to. Reading it would never end, because this stream could
  // still write into it.
  if (fseek(stream, 0, SEEK_SET) != 0) {
    checkpoint_log_system_error("write", path, errno);
    (void)file_close(stream); // As above.
    return NULL;
  }
  return stream;
}

/** {@inheritdoc} */
char *checkpoint_read_lines(const char *path, int *error_number_out) {
  size_t length = 0;
  *error_number_out = 0;
  char *text = file_read(path, &length);
  if (text == NULL) {
    *error_number_out = errno;
    return NULL;
  }
  while (length > 0 && text[length - 1] == '\0') {
    length--;
  }

  // Any other zero byte would hide what stands behind it.
  if (strlen(text) != length) {
    allocator_free(text);
    return NULL;
  }
  char *last_line_end = strrchr(text, '\n');
  char *text_end = (last_line_end == NULL) ? text : &last_line_end[1];
  text_end[0] = '\0';
  return text;
}

/** {@inheritdoc} */
void checkpoint_log_read_error(const char *path, int error_number) {
  if (error_number != 0) {
    checkpoint_log_system_error("read", path, error_number);
    return;
  }
  checkpoint_log_about_file(path, "isn't the file of a run: it has a zero byte.");
}

/** {@inheritdoc} */
int checkpoint_cut_last_piece(FILE *stream, const char *path, const char *lines) {
  size_t length = strlen(lines);
  if (file_cut(stream, length) != 0) {
    checkpoint_log_system_error("write", path, errno);
    return 1;
  }
  return 0;
}
