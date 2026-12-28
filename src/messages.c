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
 * Send a message that begins with the path of a file.
 *
 * @param enum logger_level level
 *   How important it is.
 * @param const char *path
 *   The path of the file.
 * @param const char *text
 *   What stands behind the path in the message.
 */
static void send_about_file(enum logger_level level, const char *path, const char *text) {
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(path, CHECKPOINT_PATH_LENGTH);
  int length = snprintf(message, sizeof(message), "'%s' %s", shown_path, text);
  logger_log_formatted(level, "checkpoint", message, length);
}

/** {@inheritdoc} */
void checkpoint_internal_log_about_file(const char *path, const char *text) {
  send_about_file(LOGGER_ERROR, path, text);
}

/** {@inheritdoc} */
void checkpoint_internal_warn_about_file(const char *path, const char *text) {
  send_about_file(LOGGER_WARNING, path, text);
}

/** {@inheritdoc} */
void checkpoint_internal_log_system_error(const char *action, const char *path, int error_number) {
  char reason[CHECKPOINT_REASON_SIZE] = "";
  errno = error_number;

  // It gets no path, because the message has it in front of the reason already.
  (void)file_error_text(NULL, reason, sizeof(reason)); // A reason that is cut off still helps.
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(path, CHECKPOINT_PATH_LENGTH);
  int length = snprintf(message, sizeof(message), "cannot %s '%s': %s.", action, shown_path, reason);
  logger_log_formatted(LOGGER_ERROR, "checkpoint", message, length);
}
