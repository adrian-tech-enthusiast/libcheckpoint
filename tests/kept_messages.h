/**
 * @file kept_messages.h
 * @brief Keeps the messages of the library for a test.
 */

#ifndef KEPT_MESSAGES_H
#define KEPT_MESSAGES_H

#include <stddef.h>

/**
 * Keep every message from here on, in place of the ones that were kept before.
 *
 * @return int
 *   0 on success; 1 when liblogger refuses it.
 */
int kept_messages_start(void);

/**
 * Stop, and compare what was kept.
 *
 * @param const char *expected
 *   Every message with a line end behind it, such as "ERROR checkpoint: the text.
". "" for
 *   none.
 *
 * @return int
 *   1 when it is the same; otherwise 0, and what was kept is printed.
 */
int kept_messages_are(const char *expected);

/**
 * Stop, and count what was kept.
 *
 * @return size_t
 *   How many messages came.
 */
size_t kept_messages_count(void);

#endif // KEPT_MESSAGES_H
