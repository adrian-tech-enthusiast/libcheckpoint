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
 * @file run_file.h
 * @brief Start, open, read and cut the file of a run, so that only one program has it.
 */

#ifndef RUN_FILE_H
#define RUN_FILE_H

#include <stdio.h>
#include "../include/checkpoint_run.h"
#include "../include/checkpoint_status_codes.h"

/**
 * Open a file to read and to write it, if there is one. Nothing is written, and it isn't
 * locked.
 *
 * @param const char *path
 *   The path of the file.
 * @param FILE **stream_out
 *   Receives the open file, which the caller closes. It receives NULL when the answer isn't
 *   CHECKPOINT_OK.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for an open file, CHECKPOINT_MISSING when there is none, CHECKPOINT_READ_FAILED
 *   when the system refuses it or it is something else than a file, or CHECKPOINT_NO_MEMORY.
 */
enum checkpoint_status checkpoint_internal_open_file(const char *path, FILE **stream_out, struct checkpoint_error *error);

/**
 * Open the file of a run as the only program that has it. Nothing is written.
 *
 * @param const struct checkpoint_run *run
 *   The run, for its path, and whether it needs the lock.
 * @param FILE **stream_out
 *   Receives the open file, as for checkpoint_internal_open_file().
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   As for checkpoint_internal_open_file(), and CHECKPOINT_IN_USE when a program has the file,
 *   CHECKPOINT_REPLACED when another one took its place meanwhile, and CHECKPOINT_NO_LOCKS for a
 *   drive without locks when the run needs one.
 */
enum checkpoint_status checkpoint_internal_open_locked(const struct checkpoint_run *run, FILE **stream_out, struct checkpoint_error *error);

/**
 * Start the file of a new run where there is none. It gets its name when its first lines are
 * on the disk.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *text
 *   The first lines.
 * @param FILE **stream_out
 *   Receives the open file, which the caller closes. It receives NULL when the answer isn't
 *   CHECKPOINT_OK, and a file that is there is as it was then.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for an open file, CHECKPOINT_ALREADY_THERE when there is one, and the answers of
 *   checkpoint_create() otherwise.
 */
enum checkpoint_status checkpoint_internal_create_file(const struct checkpoint_run *run, const char *text, FILE **stream_out, struct checkpoint_error *error);

/**
 * Start the file of a new run, in the place of an earlier one if there is one. That one stays
 * complete, and locked, until the new one has its name.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *text
 *   The first lines.
 * @param FILE **stream_out
 *   Receives the open file, as for checkpoint_internal_create_file().
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for an open file, and the answers of checkpoint_overwrite() otherwise.
 */
enum checkpoint_status checkpoint_internal_overwrite_file(const struct checkpoint_run *run, const char *text, FILE **stream_out, struct checkpoint_error *error);

/**
 * Read an open file up to its last line end: what follows was cut off when the run was
 * stopped. After a power failure, the file can be longer than what reached the disk, and the
 * rest reads as zero bytes. They belong to what was cut off.
 *
 * @param FILE *stream
 *   The open file, which stands at its beginning. Whatever stands at its path by now isn't read.
 * @param char **lines_out
 *   Receives the complete lines, which the caller frees. It receives NULL when the answer isn't
 *   CHECKPOINT_OK.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK for the lines, CHECKPOINT_WRONG_FORM when anything else stands behind a zero
 *   byte, CHECKPOINT_READ_FAILED, or CHECKPOINT_NO_MEMORY.
 */
enum checkpoint_status checkpoint_internal_read_lines(FILE *stream, char **lines_out, struct checkpoint_error *error);

/**
 * Take away what stands behind the complete lines of a file.
 *
 * It goes before the next part comes. If new lines took its place, a power failure could
 * leave the end of a new line without its beginning, because no file system promises an
 * order for the bytes inside a file. A line behind the end of the file is safe: after a power
 * failure, a file system leaves zeros or nothing where it is missing.
 *
 * @param FILE *stream
 *   The open file. It stands at its new end afterwards.
 * @param const char *lines
 *   The complete lines, as checkpoint_internal_read_lines() gave them.
 * @param struct checkpoint_error *error
 *   Receives the reason of a refusal. It may be NULL.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK, or CHECKPOINT_WRITE_FAILED.
 */
enum checkpoint_status checkpoint_internal_cut_last_piece(FILE *stream, const char *lines, struct checkpoint_error *error);

#endif // RUN_FILE_H
