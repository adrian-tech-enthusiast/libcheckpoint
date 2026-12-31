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
 * @file run_file.c
 * @brief Start, open, read and cut the file of a run, so that only one program has it.
 */

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <allocator.h>
#include <filehelper.h>
#include "messages.h"
#include "run_file.h"

/**
 * What came of the opening of a file.
 */
enum opening {

  /**
   * It is open, and nobody else can use it.
   */
  OPENING_LOCKED,

  /**
   * It is open, but its drive gives no lock.
   */
  OPENING_WITHOUT_LOCK,

  /**
   * There is no file.
   */
  OPENING_NO_FILE,

  /**
   * It can't be used. The reason is logged.
   */
  OPENING_FAILED,
};

/**
 * Warn that a run goes on without a lock, and say why.
 *
 * @param const char *path
 *   The path of its file.
 * @param int error_number
 *   The error of file_lock(). It is ENOLCK for a drive without locks, such as some network drives.
 */
static void warn_without_lock(const char *path, int error_number) {
  if (error_number == ENOLCK) {
    checkpoint_internal_warn_about_file(path, " has no lock, because its drive gives none. Another program that uses it isn't noticed.");
    return;
  }
  checkpoint_internal_warn_about_lock(path, error_number);
}

/**
 * Log that somebody has the file already.
 *
 * @param const char *path
 *   The path of the file.
 */
static void log_file_in_use(const char *path) {
  checkpoint_internal_log_about_file(path, " is in use by this program or another one.");
}

/**
 * Make sure that a path still leads to its file, which is locked by now. Between the opening and
 * the lock, another program can have finished with the file and taken it away. Its lock is gone
 * then, but this isn't the run's file any more.
 *
 * @param FILE *stream
 *   The open file.
 * @param const char *path
 *   Its path.
 *
 * @return int
 *   0 when it does; otherwise 1, with the reason logged.
 */
static int check_place(FILE *stream, const char *path) {
  errno = 0;
  if (file_is_at(stream, path)) {
    return 0;
  }
  if (errno == 0 || errno == ENOENT) {
    checkpoint_internal_log_about_file(path, " was taken away while it was opened. Try again.");
    return 1;
  }
  checkpoint_internal_log_system_error("cannot find ", path, errno);
  return 1;
}

/**
 * Lock an open file, so that no other program can use it until it is closed.
 *
 * @param FILE *stream
 *   The open file. It stays open, also when it can't be used.
 * @param const char *path
 *   Its path.
 *
 * @return enum opening
 *   What came of it. There is a file, so it isn't OPENING_NO_FILE.
 */
static enum opening lock_file(FILE *stream, const char *path) {
  if (file_lock(stream) != 0) {
    if (errno == ENOLCK) {
      return OPENING_WITHOUT_LOCK;
    }
    if (errno == EWOULDBLOCK) {
      log_file_in_use(path);
      return OPENING_FAILED;
    }
    checkpoint_internal_log_system_error("cannot lock ", path, errno);
    return OPENING_FAILED;
  }
  return (check_place(stream, path) == 0) ? OPENING_LOCKED : OPENING_FAILED;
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
    checkpoint_internal_log_system_error("cannot open ", path, errno);
    return 1;
  }

  // A pipe has no place to go to. Reading it would never end, because this stream could
  // still write into it.
  if (fseek(stream, 0, SEEK_SET) != 0) {
    checkpoint_internal_log_system_error("cannot open ", path, errno);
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
 * @return enum opening
 *   What came of it.
 */
static enum opening open_and_lock(const char *path, FILE **stream_out) {
  if (checkpoint_internal_open_file(path, stream_out) != 0) {
    return OPENING_FAILED;
  }
  if (*stream_out == NULL) {
    return OPENING_NO_FILE;
  }
  enum opening opening = lock_file(*stream_out, path);
  if (opening == OPENING_FAILED) {
    (void)file_close(*stream_out); // Nothing was written.
    *stream_out = NULL;
  }
  return opening;
}

/** {@inheritdoc} */
FILE* checkpoint_internal_open_stopped_file(const char *path) {
  FILE *stream = NULL;
  enum opening opening = open_and_lock(path, &stream);
  if (opening == OPENING_NO_FILE) {
    checkpoint_internal_log_system_error("cannot open ", path, ENOENT);
  }
  if (opening == OPENING_WITHOUT_LOCK) {
    warn_without_lock(path, ENOLCK);
  }
  return stream;
}

/**
 * Start the unfinished file of a new run with its first lines. Only one program at a time can
 * have it, so no other new run can begin before this one has its name.
 *
 * @param const char *path
 *   The path that the file gets later.
 * @param const char *text
 *   The lines.
 *
 * @return struct file_draft*
 *   The draft; NULL on failure, with the reason logged.
 */
static struct file_draft* start_draft(const char *path, const char *text) {
  struct file_draft *draft = file_draft_start(path);
  if (draft != NULL) {
    FILE *stream = file_draft_stream(draft);
    (void)fputs(text, stream); // The draft looks at every write before it gives the name.
    return draft;
  }
  if (errno == EWOULDBLOCK) {
    log_file_in_use(path);
    return NULL;
  }
  checkpoint_internal_log_system_error("cannot start the '.unfinished' file of ", path, errno);
  return NULL;
}

/**
 * Start the unfinished file of a new run, and then look for an earlier file. In this order,
 * two programs that start at the same time can't both see that there is none.
 *
 * @param const char *path
 *   The path that the file gets later.
 * @param const char *text
 *   Its first lines.
 * @param FILE **earlier_stream_out
 *   Receives the earlier file, open and locked, which the caller closes; NULL when there is
 *   none, and after a failure.
 *
 * @return struct file_draft*
 *   The draft; NULL on failure, with the reason logged.
 */
static struct file_draft* start_beside_earlier_file(const char *path, const char *text, FILE **earlier_stream_out) {
  *earlier_stream_out = NULL;
  struct file_draft *draft = start_draft(path, text);
  if (draft == NULL) {
    return NULL;
  }

  // Nobody is warned about an earlier file without a lock: it is replaced or refused.
  if (open_and_lock(path, earlier_stream_out) == OPENING_FAILED) {
    (void)file_draft_abandon(draft); // The next start uses what stays.
    return NULL;
  }
  return draft;
}

/**
 * Give a new file its name.
 *
 * @param struct file_draft *draft
 *   The unfinished file with its first lines. The draft is gone after the call.
 * @param const char *path
 *   The path of the file.
 *
 * @return FILE*
 *   The open and locked file, which the caller closes; NULL on failure, with the reason logged.
 */
static FILE* finish_draft(struct file_draft *draft, const char *path) {
  // With the name, the lines are on the disk: a power failure leaves no empty file.
  FILE *stream = file_draft_finish_open(draft, FILE_SYNCED);
  if (stream == NULL) {
    checkpoint_internal_log_system_error("cannot write ", path, errno);
    return NULL;
  }

  // It has the lock of the draft, unless the drive gives none.
  if (file_lock(stream) != 0) {
    warn_without_lock(path, errno);
  }
  return stream;
}

/** {@inheritdoc} */
FILE* checkpoint_internal_create_file(const char *path, const char *text) {
  FILE *earlier_stream = NULL;
  struct file_draft *draft = start_beside_earlier_file(path, text, &earlier_stream);
  if (draft == NULL) {
    return NULL;
  }
  if (earlier_stream != NULL) {
    checkpoint_internal_log_about_file(path, " is there already. checkpoint_resume() goes on with it, and checkpoint_overwrite() replaces it.");
    (void)file_close(earlier_stream); // Nothing was written.
    (void)file_draft_abandon(draft); // The next start uses what stays.
    return NULL;
  }
  return finish_draft(draft, path);
}

/** {@inheritdoc} */
FILE* checkpoint_internal_overwrite_file(const char *path, const char *text) {
  FILE *earlier_stream = NULL;
  struct file_draft *draft = start_beside_earlier_file(path, text, &earlier_stream);
  if (draft == NULL) {
    return NULL;
  }
  FILE *stream = finish_draft(draft, path);

  // It was locked until now, so that no program goes on with a file that is about to go.
  if (earlier_stream != NULL) {
    (void)file_close(earlier_stream); // Nothing was written.
  }
  return stream;
}

/**
 * Read an open file from its beginning to its end.
 *
 * @param FILE *stream
 *   The open file.
 * @param size_t *length_out
 *   Receives the number of bytes, on success only.
 *
 * @return char*
 *   The bytes, which the caller frees; NULL on failure, with the reason in errno.
 */
static char* read_whole_file(FILE *stream, size_t *length_out) {
  if (fseek(stream, 0, SEEK_END) != 0) {
    return NULL;
  }
  long length = ftell(stream);
  if (fseek(stream, 0, SEEK_SET) != 0) {
    return NULL;
  }

  // A device such as /dev/zero has the length 0, and never ends, so nothing may come from it. A
  // file that has a length is read to its end, wherever that is by now: a run can add a part
  // meanwhile.
  size_t max_length = (length > 0) ? SIZE_MAX : 0;
  return file_read_rest(stream, max_length, length_out);
}

/** {@inheritdoc} */
char* checkpoint_internal_read_lines(FILE *stream, const char *path) {
  size_t length = 0;
  char *text = read_whole_file(stream, &length);
  if (text == NULL) {
    checkpoint_internal_log_system_error("cannot read ", path, errno);
    return NULL;
  }
  while (length > 0 && text[length - 1] == '\0') {
    length--;
  }

  // Any other zero byte would hide what stands behind it.
  if (strlen(text) != length) {
    checkpoint_internal_log_about_file(path, " isn't the file of a run: it has a zero byte.");
    allocator_free(text);
    return NULL;
  }
  char *last_line_end = strrchr(text, '\n');
  char *text_end = (last_line_end == NULL) ? text : &last_line_end[1];
  text_end[0] = '\0';
  return text;
}

/** {@inheritdoc} */
int checkpoint_internal_cut_last_piece(FILE *stream, const char *path, const char *lines) {
  size_t length = strlen(lines);
  if (file_cut(stream, length) != 0) {
    checkpoint_internal_log_system_error("cannot write ", path, errno);
    return 1;
  }
  return 0;
}
