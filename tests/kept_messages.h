/**
 * @file kept_messages.h
 * @brief Keeps the messages of the library for a test.
 */

#ifndef KEPT_MESSAGES_H
#define KEPT_MESSAGES_H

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
 *   Every message with a line end behind it: the level's number, the source and the text,
 *   with a space between them. "" for none.
 *
 * @return int
 *   1 when it is the same; otherwise 0, and what was kept is printed.
 */
int kept_messages_are(const char *expected);

#endif // KEPT_MESSAGES_H
