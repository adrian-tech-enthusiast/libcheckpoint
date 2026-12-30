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
 * @file messages.c
 * @brief Send the reason of a failure to liblogger.
 */

#include <errno.h>
#include <stdio.h>
#include <filehelper.h>
#include <logger.h>
#include <strutils.h>
#include "messages.h"

/** {@inheritdoc} */
void checkpoint_internal_log_reason(const char *reason) {
  logger_log(LOGGER_ERROR, "checkpoint", reason);
}

/**
 * Send a message that has the path of a file in it. Of a long path, it shows the end.
 *
 * @param enum logger_level level
 *   How important it is.
 * @param const char *before
 *   What stands in front of the path.
 * @param const char *path
 *   The path of the file.
 * @param const char *behind
 *   What stands behind the path.
 */
static void send_about_file(enum logger_level level, const char *before, const char *path, const char *behind) {
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(path, CHECKPOINT_PATH_LENGTH);
  int length = snprintf(message, sizeof(message), "%s'%s'%s", before, shown_path, behind);
  logger_log_formatted(level, "checkpoint", message, length);
}

/** {@inheritdoc} */
void checkpoint_internal_log_about_file(const char *path, const char *behind) {
  send_about_file(LOGGER_ERROR, "", path, behind);
}

/** {@inheritdoc} */
void checkpoint_internal_warn_about_file(const char *path, const char *behind) {
  send_about_file(LOGGER_WARNING, "", path, behind);
}

/** {@inheritdoc} */
void checkpoint_internal_log_failure(const char *before, const char *path, const char *behind) {
  send_about_file(LOGGER_ERROR, before, path, behind);
}

/** {@inheritdoc} */
void checkpoint_internal_log_system_error(const char *before, const char *path, int error_number) {
  char reason[CHECKPOINT_REASON_SIZE] = "";
  errno = error_number;

  // It gets no path, because the message has it in front of the reason already.
  (void)file_error_text(NULL, reason, sizeof(reason)); // A reason that is cut off still helps.
  char behind[CHECKPOINT_REASON_SIZE + sizeof(": .")];
  (void)snprintf(behind, sizeof(behind), ": %s.", reason); // The room fits every reason.
  checkpoint_internal_log_failure(before, path, behind);
}
