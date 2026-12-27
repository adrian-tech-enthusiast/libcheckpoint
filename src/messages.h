/**
 * @file messages.h
 * @brief Send the reason of a failure to liblogger.
 */

#ifndef MESSAGES_H
#define MESSAGES_H

/**
 * The room for a message, and the most characters in one of a path, of a value's name or
 * text, and of a reason that the system gave.
 */
#define CHECKPOINT_MESSAGE_SIZE 1024
#define CHECKPOINT_PATH_LENGTH 450
#define CHECKPOINT_NAME_LENGTH 60
#define CHECKPOINT_TEXT_LENGTH 160
#define CHECKPOINT_REASON_SIZE 128

/**
 * Log a reason that is a text of its own.
 *
 * @param const char *reason
 *   The reason.
 */
void checkpoint_log_reason(const char *reason);

/**
 * Log what is wrong with a file.
 *
 * @param const char *path
 *   The path of the file.
 * @param const char *text
 *   What stands behind the path in the message, such as "is in use by another program."
 */
void checkpoint_log_about_file(const char *path, const char *text);

/**
 * Log what failed with a file, and why.
 *
 * @param const char *action
 *   What failed, such as "read".
 * @param const char *path
 *   The path of the file.
 * @param int error_number
 *   The value of errno after the failure.
 */
void checkpoint_log_system_error(const char *action, const char *path, int error_number);

#endif // MESSAGES_H
