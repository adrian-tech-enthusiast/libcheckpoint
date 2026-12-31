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
 * @file messages.h
 * @brief Send the reason of a failure to liblogger.
 */

#ifndef MESSAGES_H
#define MESSAGES_H

/**
 * The room for a whole message.
 */
#define CHECKPOINT_MESSAGE_SIZE 1024

/**
 * The most bytes that a message shows of a path. A longer one loses its beginning.
 */
#define CHECKPOINT_PATH_LENGTH 450

/**
 * The room for what a message shows of the name of a value: 60 bytes.
 */
#define CHECKPOINT_NAME_SIZE 61

/**
 * The room for what a message shows of the text of a value: 160 bytes.
 */
#define CHECKPOINT_TEXT_SIZE 161

/**
 * The room for the reason that the system gives.
 */
#define CHECKPOINT_REASON_SIZE 128

/**
 * Log a reason that is a text of its own.
 *
 * @param const char *reason
 *   The reason.
 */
void checkpoint_internal_log_reason(const char *reason);

/**
 * Log what is wrong with a file.
 *
 * @param const char *path
 *   The path of the file, with which the message begins.
 * @param const char *behind
 *   What stands behind it, from the space to the full stop, such as " is there already.".
 */
void checkpoint_internal_log_about_file(const char *path, const char *behind);

/**
 * Warn about a file. The run goes on.
 *
 * @param const char *path
 *   The path of the file, with which the message begins.
 * @param const char *behind
 *   What stands behind it, from the space to the full stop.
 */
void checkpoint_internal_warn_about_file(const char *path, const char *behind);

/**
 * Warn that a file can't be locked, with the reason of the system. The run goes on.
 *
 * @param const char *path
 *   The path of the file.
 * @param int error_number
 *   The value of errno after the failure.
 */
void checkpoint_internal_warn_about_lock(const char *path, int error_number);

/**
 * Log what can't be done with a file.
 *
 * @param const char *before
 *   What can't be done, with the space in front of the path, such as "cannot finish ".
 * @param const char *path
 *   The path of the file.
 * @param const char *behind
 *   What stands behind the path, up to the full stop.
 */
void checkpoint_internal_log_failure(const char *before, const char *path, const char *behind);

/**
 * Log what failed with a file, and the reason of the system.
 *
 * @param const char *before
 *   What failed, with the space in front of the path, such as "cannot read ".
 * @param const char *path
 *   The path of the file.
 * @param int error_number
 *   The value of errno after the failure.
 */
void checkpoint_internal_log_system_error(const char *before, const char *path, int error_number);

#endif // MESSAGES_H
