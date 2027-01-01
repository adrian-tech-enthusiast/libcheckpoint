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
#include <stdio.h>
#include <string.h>
#include <allocator.h>
#include <file.h>
#include "error.h"
#include "run_file.h"

/**
 * Say that somebody has the file already.
 *
 * @param struct checkpoint_error *error
 *   Receives the reason. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_IN_USE.
 */
static enum checkpoint_status refuse_file_in_use(struct checkpoint_error *error) {
  return checkpoint_internal_refuse(error, CHECKPOINT_IN_USE, CHECKPOINT_STEP_CHECK, "is in use by this program or another one");
}

/**
 * Say that the drive gives no lock to a run that needs one.
 *
 * @param struct checkpoint_error *error
 *   Receives the reason. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_NO_LOCKS.
 */
static enum checkpoint_status refuse_without_lock(struct checkpoint_error *error) {
  return checkpoint_internal_refuse(error, CHECKPOINT_NO_LOCKS, CHECKPOINT_STEP_CHECK, "can't be locked, because its drive gives no locks. Another program that uses it isn't noticed");
}

/**
 * Say why a file wasn't opened.
 *
 * @param enum file_status status
 *   The answer of libfile.
 * @param int system_error
 *   The number of the system that came with it.
 * @param struct checkpoint_error *error
 *   Receives the reason. It may be NULL.
 *
 * @return enum checkpoint_status
 *   The status that says the same.
 */
static enum checkpoint_status refuse_to_open(enum file_status status, int system_error, struct checkpoint_error *error) {
  if (status == FILE_IN_USE) {
    return refuse_file_in_use(error);
  }
  if (status == FILE_NO_LOCKS) {
    return refuse_without_lock(error);
  }
  if (status == FILE_REPLACED) {
    return checkpoint_internal_refuse(error, CHECKPOINT_REPLACED, CHECKPOINT_STEP_CHECK, "was taken away while it was opened. Try again");
  }
  enum checkpoint_status refusal = (status == FILE_MISSING) ? CHECKPOINT_MISSING : CHECKPOINT_READ_FAILED;
  return checkpoint_internal_refuse_system(error, refusal, CHECKPOINT_STEP_OPEN, status, system_error);
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_open_file(const char *path, FILE **stream_out, struct checkpoint_error *error) {
  // To read and to write: a run can only go on with such a file. A pipe opens at once then,
  // and doesn't wait for a program at its other end.
  int system_error = 0;
  enum file_status status = file_update(path, stream_out, &system_error);
  if (status != FILE_OK) {
    return refuse_to_open(status, system_error, error);
  }

  // Reading a pipe would never end, because this stream could still write into it. Neither does
  // a device such as /dev/zero.
  enum file_kind kind = file_find_stream_kind(*stream_out, NULL);
  if (kind != FILE_KIND_FILE) {
    (void)file_close(*stream_out, NULL); // Nothing was written.
    *stream_out = NULL;
    return refuse_to_open(FILE_WRONG_KIND, EINVAL, error);
  }
  return CHECKPOINT_OK;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_open_locked(const struct checkpoint_run *run, FILE **stream_out, struct checkpoint_error *error) {
  int system_error = 0;
  enum file_status status = file_update_locked(run->path, stream_out, &system_error);
  if (status == FILE_NO_LOCKS && run->lock == CHECKPOINT_LOCK_OPTIONAL) {
    return checkpoint_internal_open_file(run->path, stream_out, error);
  }
  return (status == FILE_OK) ? CHECKPOINT_OK : refuse_to_open(status, system_error, error);
}

/**
 * Start the unfinished file of a new run with its first lines. Only one program at a time can
 * have it, so no other new run can begin before this one has its name.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *text
 *   The lines.
 * @param struct file_draft **draft_out
 *   Receives the draft. It receives NULL when the answer isn't CHECKPOINT_OK.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for a draft.
 */
static enum checkpoint_status start_draft(const struct checkpoint_run *run, const char *text, struct file_draft **draft_out, struct checkpoint_error *error) {
  int system_error = 0;
  enum file_status status = file_draft_start(run->path, draft_out, &system_error);
  if (status == FILE_IN_USE) {
    return refuse_file_in_use(error);
  }
  if (status != FILE_OK) {
    return checkpoint_internal_refuse_system(error, CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_START, status, system_error);
  }

  // The file that gets its name keeps the lock of the draft, so this is the time to ask.
  if (run->lock == CHECKPOINT_LOCK_NEEDED && !file_draft_has_lock(*draft_out)) {
    (void)file_draft_abandon(draft_out, NULL); // The next start uses what stays.
    return refuse_without_lock(error);
  }
  FILE *stream = file_draft_stream(*draft_out);
  (void)fputs(text, stream); // The draft looks at every write before it gives the name.
  return CHECKPOINT_OK;
}

/**
 * Start the unfinished file of a new run, and then look for an earlier file. In this order,
 * two programs that start at the same time can't both see that there is none.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *text
 *   Its first lines.
 * @param struct file_draft **draft_out
 *   Receives the draft. It receives NULL when the answer isn't CHECKPOINT_OK.
 * @param FILE **earlier_stream_out
 *   Receives the earlier file, open and locked, which the caller closes. It receives NULL when
 *   there is none, and when the answer isn't CHECKPOINT_OK.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for a draft, with an earlier file or without one.
 */
static enum checkpoint_status start_beside_earlier_file(const struct checkpoint_run *run, const char *text, struct file_draft **draft_out, FILE **earlier_stream_out, struct checkpoint_error *error) {
  *earlier_stream_out = NULL;
  enum checkpoint_status status = start_draft(run, text, draft_out, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  status = checkpoint_internal_open_locked(run, earlier_stream_out, error);
  if (status == CHECKPOINT_MISSING) {
    checkpoint_internal_clear_error(error);
    return CHECKPOINT_OK;
  }
  if (status != CHECKPOINT_OK) {
    (void)file_draft_abandon(draft_out, NULL); // The next start uses what stays.
  }
  return status;
}

/**
 * Give a new file its name.
 *
 * @param struct file_draft **draft
 *   The unfinished file with its first lines. The draft is gone after the call.
 * @param FILE **stream_out
 *   Receives the open file with the lock of the draft, which the caller closes. It receives NULL
 *   when the answer isn't CHECKPOINT_OK.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK, CHECKPOINT_WRITE_FAILED, or CHECKPOINT_NO_MEMORY.
 */
static enum checkpoint_status finish_draft(struct file_draft **draft, FILE **stream_out, struct checkpoint_error *error) {
  // With the name, the lines are on the disk: a power failure leaves no empty file.
  int system_error = 0;
  enum file_status status = file_draft_finish_open(draft, FILE_SYNCED, stream_out, &system_error);

  // A file whose folder isn't on the disk has its name already, and the earlier one is gone. So
  // the run begins.
  if (status == FILE_OK || status == FILE_NAME_NOT_SYNCED) {
    return CHECKPOINT_OK;
  }
  return checkpoint_internal_refuse_system(error, CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_WRITE, status, system_error);
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_create_file(const struct checkpoint_run *run, const char *text, FILE **stream_out, struct checkpoint_error *error) {
  *stream_out = NULL;
  struct file_draft *draft = NULL;
  FILE *earlier_stream = NULL;
  enum checkpoint_status status = start_beside_earlier_file(run, text, &draft, &earlier_stream, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  if (earlier_stream != NULL) {
    (void)file_close(earlier_stream, NULL); // Nothing was written.
    (void)file_draft_abandon(&draft, NULL); // The next start uses what stays.
    return checkpoint_internal_refuse(error, CHECKPOINT_ALREADY_THERE, CHECKPOINT_STEP_CHECK, "is there already. checkpoint_resume() goes on with it, and checkpoint_overwrite() replaces it");
  }
  return finish_draft(&draft, stream_out, error);
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_overwrite_file(const struct checkpoint_run *run, const char *text, FILE **stream_out, struct checkpoint_error *error) {
  *stream_out = NULL;
  struct file_draft *draft = NULL;
  FILE *earlier_stream = NULL;
  enum checkpoint_status status = start_beside_earlier_file(run, text, &draft, &earlier_stream, error);
  if (status != CHECKPOINT_OK) {
    return status;
  }
  status = finish_draft(&draft, stream_out, error);

  // It was locked until now, so that no program goes on with a file that is about to go.
  if (earlier_stream != NULL) {
    (void)file_close(earlier_stream, NULL); // Nothing was written.
  }
  return status;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_read_lines(FILE *stream, char **lines_out, struct checkpoint_error *error) {
  // It is read to its end, wherever that is by now: a run can add a part meanwhile.
  char *text = NULL;
  size_t length = 0;
  int system_error = 0;
  *lines_out = NULL;
  enum file_status status = file_read_rest(stream, FILE_NO_LIMIT, &text, &length, &system_error);
  if (status != FILE_OK) {
    return checkpoint_internal_refuse_system(error, CHECKPOINT_READ_FAILED, CHECKPOINT_STEP_READ, status, system_error);
  }
  while (length > 0 && text[length - 1] == '\0') {
    length--;
  }

  // Any other zero byte would hide what stands behind it.
  if (strlen(text) != length) {
    allocator_free(text);
    return checkpoint_internal_refuse(error, CHECKPOINT_WRONG_FORM, CHECKPOINT_STEP_CHECK, "isn't the file of a run: it has a zero byte");
  }
  char *last_line_end = strrchr(text, '\n');
  char *text_end = (last_line_end == NULL) ? text : &last_line_end[1];
  text_end[0] = '\0';
  *lines_out = text;
  return CHECKPOINT_OK;
}

/** {@inheritdoc} */
enum checkpoint_status checkpoint_internal_cut_last_piece(FILE *stream, const char *lines, struct checkpoint_error *error) {
  size_t length = strlen(lines);
  int system_error = 0;
  enum file_status status = file_cut(stream, length, &system_error);
  if (status != FILE_OK) {
    return checkpoint_internal_refuse_system(error, CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_WRITE, status, system_error);
  }
  return CHECKPOINT_OK;
}
