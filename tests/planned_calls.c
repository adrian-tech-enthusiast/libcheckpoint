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
 * @brief Replaces eight functions of libfile, so that a test can let them fail, or let another
 *   program do something in the middle of a call.
 */

/**
 * For fileno(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdio.h>
#include <sys/file.h>
#include <file.h>
#include "checked_files.h"
#include "planned_calls.h"

/**
 * The plan of the test that runs, and what has come of it so far.
 */
static struct call_plan current_plan;
static struct call_report current_report;

/**
 * Call libfile's own file_update_locked().
 *
 * @param const char *path
 *   The path of the file.
 * @param FILE **stream_out
 *   Receives the open file, or NULL.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile.
 */
enum file_status __real_file_update_locked(const char *path, FILE **stream_out, int *system_error_out);

/**
 * Open a file with its lock, unless the plan has another answer, and let another program work.
 *
 * @param const char *path
 *   The path of the file.
 * @param FILE **stream_out
 *   Receives the open file, or NULL.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile or of the plan.
 */
enum file_status __wrap_file_update_locked(const char *path, FILE **stream_out, int *system_error_out);

/**
 * Call libfile's own file_update().
 *
 * @param const char *path
 *   The path of the file.
 * @param FILE **stream_out
 *   Receives the open file, or NULL.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile.
 */
enum file_status __real_file_update(const char *path, FILE **stream_out, int *system_error_out);

/**
 * Open a file without a lock, and count it.
 *
 * @param const char *path
 *   The path of the file.
 * @param FILE **stream_out
 *   Receives the open file, or NULL.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile or of the plan.
 */
enum file_status __wrap_file_update(const char *path, FILE **stream_out, int *system_error_out);

/**
 * Call libfile's own file_draft_has_lock().
 *
 * @param const struct file_draft *draft
 *   The unfinished file.
 *
 * @return bool
 *   True when it has.
 */
bool __real_file_draft_has_lock(const struct file_draft *draft);

/**
 * Tell whether a draft has its lock, unless the plan says that it has none.
 *
 * @param const struct file_draft *draft
 *   The unfinished file.
 *
 * @return bool
 *   True when it has.
 */
bool __wrap_file_draft_has_lock(const struct file_draft *draft);

/**
 * Call libfile's own file_read_rest().
 *
 * @param FILE *stream
 *   The open file.
 * @param size_t max_length
 *   The most bytes.
 * @param char **bytes_out
 *   Receives the bytes, or NULL.
 * @param size_t *length_out
 *   Receives their number.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile.
 */
enum file_status __real_file_read_rest(FILE *stream, size_t max_length, char **bytes_out, size_t *length_out, int *system_error_out);

/**
 * Read a file, unless the plan has an error for it, and let another program work before.
 *
 * @param FILE *stream
 *   The open file.
 * @param size_t max_length
 *   The most bytes.
 * @param char **bytes_out
 *   Receives the bytes, or NULL.
 * @param size_t *length_out
 *   Receives their number.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile or of the plan.
 */
enum file_status __wrap_file_read_rest(FILE *stream, size_t max_length, char **bytes_out, size_t *length_out, int *system_error_out);

/**
 * Call libfile's own file_draft_finish_open().
 *
 * @param struct file_draft **draft
 *   The address of the unfinished file.
 * @param enum file_sync sync
 *   Whether to wait until the file is on the disk.
 * @param FILE **stream_out
 *   Receives the open file, or NULL.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile.
 */
enum file_status __real_file_draft_finish_open(struct file_draft **draft, enum file_sync sync, FILE **stream_out, int *system_error_out);

/**
 * Give the run's file its name, unless the plan has an error for it. Both files have to be locked
 * by then, the unfinished one and an earlier one.
 *
 * @param struct file_draft **draft
 *   The address of the unfinished file.
 * @param enum file_sync sync
 *   Whether to wait until the file is on the disk.
 * @param FILE **stream_out
 *   Receives the open file, or NULL.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile or of the plan.
 */
enum file_status __wrap_file_draft_finish_open(struct file_draft **draft, enum file_sync sync, FILE **stream_out, int *system_error_out);

/**
 * Call libfile's own file_cut().
 *
 * @param FILE *stream
 *   The open file.
 * @param size_t length
 *   How many bytes stay.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile.
 */
enum file_status __real_file_cut(FILE *stream, size_t length, int *system_error_out);

/**
 * Cut a file, unless the plan has an error for it.
 *
 * @param FILE *stream
 *   The open file.
 * @param size_t length
 *   How many bytes stay.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile or of the plan.
 */
enum file_status __wrap_file_cut(FILE *stream, size_t length, int *system_error_out);

/**
 * Call libfile's own file_delete().
 *
 * @param const char *path
 *   Its path.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile.
 */
enum file_status __real_file_delete(const char *path, int *system_error_out);

/**
 * Delete a file, unless the plan has an error for it, and count it when nobody has locked it.
 *
 * @param const char *path
 *   Its path.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile or of the plan.
 */
enum file_status __wrap_file_delete(const char *path, int *system_error_out);

/**
 * Call libfile's own file_close().
 *
 * @param FILE *stream
 *   The open file.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile.
 */
enum file_status __real_file_close(FILE *stream, int *system_error_out);

/**
 * Close a file, and say what the plan says.
 *
 * @param FILE *stream
 *   The open file.
 * @param int *system_error_out
 *   Receives the number of the system.
 *
 * @return enum file_status
 *   The answer of libfile or of the plan.
 */
enum file_status __wrap_file_close(FILE *stream, int *system_error_out);
/** {@inheritdoc} */
void planned_calls_start(struct call_plan plan) {
  current_plan = plan;
  current_report = (struct call_report){.lock_count = 0};
}

/** {@inheritdoc} */
struct call_report planned_calls_stop(void) {
  current_plan = (struct call_plan){.lock_error = 0};
  return current_report;
}

/**
 * Let another program work, when the plan has one.
 *
 * @param other_program_function program
 *   What it does, or NULL.
 */
static void run_program(other_program_function program) {
  if (program != NULL) {
    current_report.wrong_count += program();
  }
}

/**
 * Give an answer of the plan.
 *
 * @param enum file_status status
 *   The status.
 * @param int system_error
 *   The number of the system.
 * @param int *system_error_out
 *   Receives the number. It may be NULL.
 *
 * @return enum file_status
 *   The status.
 */
static enum file_status answer_as_planned(enum file_status status, int system_error, int *system_error_out) {
  if (system_error_out != NULL) {
    *system_error_out = system_error;
  }
  return status;
}

/** {@inheritdoc} */
enum file_status __wrap_file_update_locked(const char *path, FILE **stream_out, int *system_error_out) {
  current_report.lock_count++;
  run_program(current_plan.lock_program);
  enum file_status status = __real_file_update_locked(path, stream_out, system_error_out);

  // A file that isn't there can't be refused for its lock.
  if (status == FILE_OK && current_plan.lock_status != FILE_OK) {
    enum file_status close_status = __real_file_close(*stream_out, NULL);
    current_report.wrong_count += (close_status != FILE_OK);
    *stream_out = NULL;
    return answer_as_planned(current_plan.lock_status, current_plan.lock_error, system_error_out);
  }

  // The other program starts a run too, which looks for a file itself.
  other_program_function program = current_plan.look_program;
  current_plan.look_program = NULL;
  run_program(program);
  return status;
}

/** {@inheritdoc} */
enum file_status __wrap_file_update(const char *path, FILE **stream_out, int *system_error_out) {
  current_report.plain_count++;
  return __real_file_update(path, stream_out, system_error_out);
}

/** {@inheritdoc} */
bool __wrap_file_draft_has_lock(const struct file_draft *draft) {
  return __real_file_draft_has_lock(draft) && !current_plan.is_draft_unlocked;
}

/** {@inheritdoc} */
enum file_status __wrap_file_read_rest(FILE *stream, size_t max_length, char **bytes_out, size_t *length_out, int *system_error_out) {
  run_program(current_plan.read_program);
  if (current_plan.read_error != 0) {
    *bytes_out = NULL;
    *length_out = 0;
    return answer_as_planned(FILE_READ_FAILED, current_plan.read_error, system_error_out);
  }
  return __real_file_read_rest(stream, max_length, bytes_out, length_out, system_error_out);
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
  int descriptor = fileno(stream);
  if (flock(descriptor, LOCK_EX | LOCK_NB) == 0) {
    current_report.unlocked_count++;
  }
  (void)fclose(stream); // It was only read.
}

/** {@inheritdoc} */
enum file_status __wrap_file_delete(const char *path, int *system_error_out) {
  count_unlocked_file(path);
  if (current_plan.delete_error != 0) {
    return answer_as_planned(FILE_WRITE_FAILED, current_plan.delete_error, system_error_out);
  }
  return __real_file_delete(path, system_error_out);
}

/** {@inheritdoc} */
enum file_status __wrap_file_cut(FILE *stream, size_t length, int *system_error_out) {
  if (current_plan.cut_error != 0) {
    return answer_as_planned(FILE_WRITE_FAILED, current_plan.cut_error, system_error_out);
  }
  return __real_file_cut(stream, length, system_error_out);
}

/** {@inheritdoc} */
enum file_status __wrap_file_close(FILE *stream, int *system_error_out) {
  enum file_status status = __real_file_close(stream, system_error_out);
  if (current_plan.close_error != 0) {
    return answer_as_planned(FILE_WRITE_FAILED, current_plan.close_error, system_error_out);
  }
  return status;
}

/** {@inheritdoc} */
enum file_status __wrap_file_draft_finish_open(struct file_draft **draft, enum file_sync sync, FILE **stream_out, int *system_error_out) {
  count_unlocked_file(TEST_NEW_PATH);
  count_unlocked_file(TEST_PATH);
  if (sync != FILE_SYNCED) {
    current_report.unsynced_count++;
  }
  if (current_plan.name_error != 0) {
    enum file_status abandon_status = file_draft_abandon(draft, NULL);
    current_report.wrong_count += (abandon_status != FILE_OK);
    *stream_out = NULL;
    return answer_as_planned(FILE_WRITE_FAILED, current_plan.name_error, system_error_out);
  }
  enum file_status status = __real_file_draft_finish_open(draft, sync, stream_out, system_error_out);
  if (status == FILE_OK && current_plan.folder_error != 0) {
    return answer_as_planned(FILE_NAME_NOT_SYNCED, current_plan.folder_error, system_error_out);
  }
  return status;
}
