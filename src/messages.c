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
void checkpoint_log_reason(const char *reason) {
  logger_log(LOGGER_ERROR, "checkpoint", reason, 0);
}

/** {@inheritdoc} */
void checkpoint_log_about_file(const char *path, const char *text) {
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(path, CHECKPOINT_PATH_LENGTH);
  int length = snprintf(message, sizeof(message), "'%s' %s", shown_path, text);
  logger_log(LOGGER_ERROR, "checkpoint", message, length);
}

/** {@inheritdoc} */
void checkpoint_log_system_error(const char *action, const char *path, int error_number) {
  char reason[CHECKPOINT_REASON_SIZE] = "";
  errno = error_number;
  (void)file_error_text(NULL, reason, sizeof(reason)); // A reason that is cut off still helps.
  char message[CHECKPOINT_MESSAGE_SIZE];
  const char *shown_path = st_text_end(path, CHECKPOINT_PATH_LENGTH);
  int length = snprintf(message, sizeof(message), "cannot %s '%s': %s.", action, shown_path, reason);
  logger_log(LOGGER_ERROR, "checkpoint", message, length);
}
