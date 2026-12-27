/**
 * @file run_file.h
 * @brief Start, open, read and cut the file of a run, so that only one program has it.
 */

#ifndef RUN_FILE_H
#define RUN_FILE_H

#include <stdio.h>

/**
 * Open a file to read and to write it, if there is one. Nothing is written, and it isn't
 * locked.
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
int checkpoint_internal_open_file(const char *path, FILE **stream_out);

/**
 * Open and lock the file of a run that was stopped. Nothing is written.
 *
 * @param const char *path
 *   The path of the file.
 *
 * @return FILE*
 *   The open file, which the caller closes; NULL on failure, with the reason logged.
 */
FILE* checkpoint_internal_open_stopped_file(const char *path);

/**
 * Start the file of a new run where there is none. It gets its name when its first lines are
 * on the disk.
 *
 * @param const char *path
 *   The path of the file.
 * @param const char *text
 *   The first lines.
 *
 * @return FILE*
 *   The open and locked file, which the caller closes. NULL on failure, with the reason
 *   logged, and a file that is there as it was.
 */
FILE* checkpoint_internal_create_file(const char *path, const char *text);

/**
 * Start the file of a new run, in the place of an earlier one if there is one. That one stays
 * complete, and locked, until the new one has its name.
 *
 * @param const char *path
 *   The path of the file.
 * @param const char *text
 *   The first lines.
 *
 * @return FILE*
 *   The open and locked file, which the caller closes. NULL on failure, with the reason
 *   logged, and the earlier file as it was.
 */
FILE* checkpoint_internal_overwrite_file(const char *path, const char *text);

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
char* checkpoint_internal_read_lines(const char *path, int *error_number_out);

/**
 * Log why checkpoint_internal_read_lines() gave nothing.
 *
 * @param const char *path
 *   The path of the file.
 * @param int error_number
 *   What it gave.
 */
void checkpoint_internal_log_read_error(const char *path, int error_number);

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
 * @param const char *path
 *   Its path, for the message.
 * @param const char *lines
 *   The complete lines, as checkpoint_internal_read_lines() gave them.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged.
 */
int checkpoint_internal_cut_last_piece(FILE *stream, const char *path, const char *lines);

#endif // RUN_FILE_H
