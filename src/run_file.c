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
 * Warn when a file has no lock, as on some network drives. The run goes on all the same.
 *
 * @param FILE *stream
 *   The open file. It has its lock already, unless the drive gives none.
 * @param const char *path
 *   Its path, for the message.
 */
static void warn_without_lock(FILE *stream, const char *path) {
  if (file_lock(stream) != 0) {
    checkpoint_internal_warn_about_file(path, "has no lock, because its drive gives none. Another program that uses it isn't noticed.");
  }
}

/**
 * Look whether a file that is locked now is still the one at its path. Between the opening and
 * the lock, another program can have finished with it and taken it away. Its lock is gone then,
 * but this isn't the run's file any more.
 *
 * @param FILE *stream
 *   The open file.
 * @param const char *path
 *   Its path.
 *
 * @return int
 *   0 when it is; otherwise 1, with the reason logged.
 */
static int check_locked_file(FILE *stream, const char *path) {
  if (file_is_at(stream, path)) {
    return 0;
  }
  checkpoint_internal_log_about_file(path, "is in use by another program.");
  return 1;
}

/**
 * Lock an open file, so that no other program can use it until it is closed.
 *
 * @param FILE *stream
 *   The open file.
 * @param const char *path
 *   Its path.
 *
 * @return int
 *   0 on success, also on a drive without locks; otherwise 1, with the reason logged. The
 *   file stays open.
 */
static int lock_file(FILE *stream, const char *path) {
  if (file_lock(stream) == 0) {
    return check_locked_file(stream, path);
  }

  // Nobody is warned here, because an earlier file can also be one that is replaced or refused.
  // When a run gets the file, warn_without_lock() asks for the lock once more.
  if (errno == ENOLCK) {
    return 0;
  }
  if (errno == EWOULDBLOCK) {
    checkpoint_internal_log_about_file(path, "is in use by another program.");
    return 1;
  }
  checkpoint_internal_log_system_error("lock", path, errno);
  return 1;
}

/** {@inheritdoc} */
int checkpoint_internal_open_file(const char *path, FILE **stream_out) {
  *stream_out = NULL;

  // To read and to write: a run can only go on with such a file. A pipe opens at once then,
  // and doesn't wait for a program at its other end.
  FILE *stream = file_update(path);
  if (stream == NULL && errno == ENOENT) {
    return 0;
  }
  if (stream == NULL) {
    checkpoint_internal_log_system_error("open", path, errno);
    return 1;
  }

  // A pipe has no place to go to. Reading it would never end, because this stream could
  // still write into it.
  if (fseek(stream, 0, SEEK_SET) != 0) {
    checkpoint_internal_log_system_error("open", path, errno);
    (void)file_close(stream); // Nothing was written.
    return 1;
  }
  *stream_out = stream;
  return 0;
}

/**
 * Open and lock the file at a path, if there is one.
 *
 * @param const char *path
 *   The path of the file.
 * @param FILE **stream_out
 *   Receives the open file, which the caller closes; NULL when there is none, and after a
 *   failure.
 *
 * @return int
 *   0 on success, also without a file; otherwise 1, with the reason logged.
 */
static int open_and_lock(const char *path, FILE **stream_out) {
  if (checkpoint_internal_open_file(path, stream_out) != 0) {
    return 1;
  }
  if (*stream_out == NULL || lock_file(*stream_out, path) == 0) {
    return 0;
  }
  (void)file_close(*stream_out); // Nothing was written.
  *stream_out = NULL;
  return 1;
}

/** {@inheritdoc} */
FILE* checkpoint_internal_open_stopped_file(const char *path) {
  FILE *stream = NULL;
  if (open_and_lock(path, &stream) != 0) {
    return NULL;
  }
  if (stream == NULL) {
    checkpoint_internal_log_system_error("open", path, ENOENT);
    return NULL;
  }
  warn_without_lock(stream, path);
  return stream;
}

/**
 * Start the unfinished file of a new run. Only one program at a time can have it, so no other
 * new run can begin before this one has its name.
 *
 * @param const char *path
 *   The path that the file gets later.
 *
 * @return struct file_draft*
 *   The draft; NULL on failure, with the reason logged.
 */
static struct file_draft* start_draft(const char *path) {
  struct file_draft *draft = file_draft_start(path);
  if (draft != NULL) {
    return draft;
  }
  if (errno == EWOULDBLOCK) {
    checkpoint_internal_log_about_file(path, "is in use by another program.");
    return NULL;
  }
  checkpoint_internal_log_system_error("start the '.unfinished' file of", path, errno);
  return NULL;
}

/**
 * Start the unfinished file of a new run, and then look for an earlier file. In this order,
 * two programs that start at the same time can't both see that there is none.
 *
 * @param const char *path
 *   The path that the file gets later.
 * @param FILE **earlier_stream_out
 *   Receives the earlier file, open and locked, which the caller closes; NULL when there is
 *   none, and after a failure.
 *
 * @return struct file_draft*
 *   The draft; NULL on failure, with the reason logged.
 */
static struct file_draft* start_beside_earlier_file(const char *path, FILE **earlier_stream_out) {
  *earlier_stream_out = NULL;
  struct file_draft *draft = start_draft(path);
  if (draft == NULL) {
    return NULL;
  }
  if (open_and_lock(path, earlier_stream_out) != 0) {
    (void)file_draft_abandon(draft); // The next start uses what stays.
    return NULL;
  }
  return draft;
}

/**
 * Write the first lines of a new file, and give it its name.
 *
 * @param struct file_draft *draft
 *   The unfinished file. It is gone after the call.
 * @param const char *path
 *   The path of the file.
 * @param const char *text
 *   The lines.
 *
 * @return FILE*
 *   The open and locked file, which the caller closes; NULL on failure, with the reason logged.
 */
static FILE* write_and_name(struct file_draft *draft, const char *path, const char *text) {
  FILE *draft_stream = file_draft_stream(draft);
  (void)fputs(text, draft_stream); // The draft looks at every write before it gives the name.

  // With the name, the lines are on the disk: a power failure leaves no empty file.
  FILE *stream = file_draft_finish_open(draft, FILE_SYNCED);
  if (stream == NULL) {
    checkpoint_internal_log_system_error("write", path, errno);
    return NULL;
  }
  warn_without_lock(stream, path);
  return stream;
}

/** {@inheritdoc} */
FILE* checkpoint_internal_create_file(const char *path, const char *text) {
  FILE *earlier_stream = NULL;
  struct file_draft *draft = start_beside_earlier_file(path, &earlier_stream);
  if (draft == NULL) {
    return NULL;
  }
  if (earlier_stream != NULL) {
    checkpoint_internal_log_about_file(path, "is there already. checkpoint_resume() goes on with it, and checkpoint_overwrite() replaces it.");
    (void)file_close(earlier_stream); // Nothing was written.
    (void)file_draft_abandon(draft); // The next start uses what stays.
    return NULL;
  }
  return write_and_name(draft, path, text);
}

/** {@inheritdoc} */
FILE* checkpoint_internal_overwrite_file(const char *path, const char *text) {
  FILE *earlier_stream = NULL;
  struct file_draft *draft = start_beside_earlier_file(path, &earlier_stream);
  if (draft == NULL) {
    return NULL;
  }
  FILE *stream = write_and_name(draft, path, text);

  // It was locked until now, so that no program goes on with a file that is about to go.
  if (earlier_stream != NULL) {
    (void)file_close(earlier_stream); // Nothing was written.
  }
  return stream;
}

/** {@inheritdoc} */
char* checkpoint_internal_read_lines(const char *path, int *error_number_out) {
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
void checkpoint_internal_log_read_error(const char *path, int error_number) {
  if (error_number != 0) {
    checkpoint_internal_log_system_error("read", path, error_number);
    return;
  }
  checkpoint_internal_log_about_file(path, "isn't the file of a run: it has a zero byte.");
}

/** {@inheritdoc} */
int checkpoint_internal_cut_last_piece(FILE *stream, const char *path, const char *lines) {
  size_t length = strlen(lines);
  if (file_cut(stream, length) != 0) {
    checkpoint_internal_log_system_error("write", path, errno);
    return 1;
  }
  return 0;
}
