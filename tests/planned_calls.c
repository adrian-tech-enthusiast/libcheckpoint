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
 * @file planned_calls.c
 * @brief Replaces six functions of libfile, and fseek(), so that a test can let them fail, or
 *   let another program do something in the middle of a call.
 */

#include <errno.h>
#include <stdio.h>
#include <filehelper.h>
#include "planned_calls.h"
#include "test_files.h"

/**
 * The plan of the test that runs, and what has come of it so far.
 */
static struct call_plan current_plan;
static struct call_report current_report;

/**
 * Call libfile's own file_lock().
 *
 * @param FILE *stream
 *   The open file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __real_file_lock(FILE *stream);

/**
 * Do what the plan says for a call of file_lock().
 *
 * @param FILE *stream
 *   The open file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __wrap_file_lock(FILE *stream);

/**
 * Call libfile's own file_delete().
 *
 * @param const char *path
 *   Its path.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __real_file_delete(const char *path);

/**
 * Delete a file, unless the plan has an error for it, and count it when nobody has locked it.
 *
 * @param const char *path
 *   Its path.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __wrap_file_delete(const char *path);

/**
 * Call libfile's own file_cut().
 *
 * @param FILE *stream
 *   The open file.
 * @param size_t length
 *   How many bytes stay.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __real_file_cut(FILE *stream, size_t length);

/**
 * Cut a file, unless the plan has an error for it.
 *
 * @param FILE *stream
 *   The open file.
 * @param size_t length
 *   How many bytes stay.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __wrap_file_cut(FILE *stream, size_t length);

/**
 * Call libfile's own file_draft_finish_open().
 *
 * @param struct file_draft *draft
 *   The unfinished file.
 * @param enum file_sync sync
 *   Whether to wait until the file is on the disk.
 *
 * @return FILE*
 *   The open file; NULL on failure, with the reason in errno.
 */
FILE* __real_file_draft_finish_open(struct file_draft *draft, enum file_sync sync);

/**
 * Give the run's file its name, unless the plan has an error for it. Both files have to be
 * locked by then, the unfinished one and an earlier one.
 *
 * @param struct file_draft *draft
 *   The unfinished file.
 * @param enum file_sync sync
 *   Whether to wait until the file is on the disk.
 *
 * @return FILE*
 *   The open file; NULL on failure, with the reason in errno.
 */
FILE* __wrap_file_draft_finish_open(struct file_draft *draft, enum file_sync sync);

/**
 * Call libfile's own file_close().
 *
 * @param FILE *stream
 *   The open file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __real_file_close(FILE *stream);

/**
 * Close a file, and say what the plan says.
 *
 * @param FILE *stream
 *   The open file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __wrap_file_close(FILE *stream);

/**
 * Call libfile's own file_update().
 *
 * @param const char *path
 *   Its path.
 *
 * @return FILE*
 *   The open file; NULL when there is none or it can't be opened, with the reason in errno.
 */
FILE* __real_file_update(const char *path);

/**
 * Open a file to read and to write it, and then do what the plan says.
 *
 * @param const char *path
 *   Its path.
 *
 * @return FILE*
 *   The open file; NULL when there is none or it can't be opened, with the reason in errno.
 */
FILE* __wrap_file_update(const char *path);

/**
 * Call C's own fseek().
 *
 * @param FILE *stream
 *   The open file.
 * @param long offset
 *   The place, counted from the origin.
 * @param int origin
 *   SEEK_SET, SEEK_CUR or SEEK_END.
 *
 * @return int
 *   0 on success; otherwise another number, with the reason in errno.
 */
int __real_fseek(FILE *stream, long offset, int origin);

/**
 * Do what the plan says for a call of fseek().
 *
 * @param FILE *stream
 *   The open file.
 * @param long offset
 *   The place, counted from the origin.
 * @param int origin
 *   SEEK_SET, SEEK_CUR or SEEK_END.
 *
 * @return int
 *   0 on success; otherwise another number, with the reason in errno.
 */
int __wrap_fseek(FILE *stream, long offset, int origin);

/** {@inheritdoc} */
void planned_calls_start(struct call_plan plan) {
  current_plan = plan;
  current_report = (struct call_report){.lock_count = 0};
}

/** {@inheritdoc} */
struct call_report planned_calls_stop(void) {
  current_plan = (struct call_plan){.lock_number = 0};
  return current_report;
}

/** {@inheritdoc} */
int planned_calls_lock_for_other(FILE *stream) {
  return __real_file_lock(stream);
}

/** {@inheritdoc} */
int __wrap_file_lock(FILE *stream) {
  current_report.lock_count++;
  if (current_report.lock_count == current_plan.lock_number && current_plan.program != NULL) {
    current_report.wrong_count += current_plan.program();
  }
  if (current_plan.lock_error != 0 && current_report.lock_count >= current_plan.lock_number) {
    errno = current_plan.lock_error;
    return 1;
  }
  return __real_file_lock(stream);
}

/** {@inheritdoc} */
FILE* __wrap_file_update(const char *path) {
  FILE *stream = __real_file_update(path);
  int error = errno;
  current_report.look_count++;
  if (current_report.look_count == 1 && current_plan.look_program != NULL) {
    current_report.wrong_count += current_plan.look_program();
  }
  errno = error; // The library asks for the reason.
  return stream;
}

/** {@inheritdoc} */
int __wrap_fseek(FILE *stream, long offset, int origin) {
  current_report.seek_count++;
  if (current_report.seek_count == current_plan.seek_number && current_plan.seek_program != NULL) {
    current_report.wrong_count += current_plan.seek_program();
  }
  if (current_plan.seek_error != 0 && current_report.seek_count == current_plan.seek_number) {
    errno = current_plan.seek_error;
    return -1;
  }
  return __real_fseek(stream, offset, origin);
}

/**
 * Count a file that is there and that nobody has locked.
 *
 * @param const char *path
 *   Its path.
 */
static void count_unlocked_file(const char *path) {
  FILE *stream = fopen(path, "rb");
  if (stream == NULL) {
    return;
  }
  if (__real_file_lock(stream) == 0) {
    current_report.unlocked_count++;
  }
  (void)fclose(stream); // It was only read.
}

/** {@inheritdoc} */
int __wrap_file_delete(const char *path) {
  count_unlocked_file(path);
  if (current_plan.delete_error != 0) {
    errno = current_plan.delete_error;
    return 1;
  }
  return __real_file_delete(path);
}

/** {@inheritdoc} */
int __wrap_file_cut(FILE *stream, size_t length) {
  if (current_plan.cut_error != 0) {
    errno = current_plan.cut_error;
    return 1;
  }
  return __real_file_cut(stream, length);
}

/** {@inheritdoc} */
int __wrap_file_close(FILE *stream) {
  int status = __real_file_close(stream);
  if (current_plan.close_error != 0) {
    errno = current_plan.close_error;
    return 1;
  }
  return status;
}

/** {@inheritdoc} */
FILE* __wrap_file_draft_finish_open(struct file_draft *draft, enum file_sync sync) {
  count_unlocked_file(TEST_NEW_PATH);
  count_unlocked_file(TEST_PATH);
  if (sync != FILE_SYNCED) {
    current_report.unsynced_count++;
  }
  if (current_plan.name_error != 0) {
    (void)file_draft_abandon(draft); // The test notices an unfinished file that stays.
    errno = current_plan.name_error;
    return NULL;
  }
  return __real_file_draft_finish_open(draft, sync);
}
