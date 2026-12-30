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
 * @file kept_messages.h
 * @brief Keeps the messages of the library for a test.
 */

#ifndef KEPT_MESSAGES_H
#define KEPT_MESSAGES_H

#include <stddef.h>

/**
 * What every message of the library about a failure begins with: its level and the source.
 */
#define MESSAGE_START "ERROR checkpoint: "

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
 *   Every message with a line end behind it, such as "ERROR checkpoint: the text.\n".
 *   "" for none.
 *
 * @return int
 *   1 when it is the same; otherwise 0, and what was kept is printed.
 */
int kept_messages_are(const char *expected);

/**
 * Stop, and compare what was kept with a list of failures.
 *
 * @param const char *const *reasons
 *   The reason of each message, in their order, without MESSAGE_START and the line end.
 * @param size_t reason_count
 *   How many there are. Together, they are shorter than 2,000 characters.
 *
 * @return int
 *   1 when they are the same; otherwise 0, and what was kept is printed.
 */
int kept_messages_are_reasons(const char *const *reasons, size_t reason_count);

/**
 * Stop, and compare what was kept with the reasons that a single failure can have.
 *
 * @param const char *const *starts
 *   How each reason begins, without MESSAGE_START. What follows can be the words of another
 *   library.
 * @param size_t start_count
 *   How many there are.
 *
 * @return int
 *   1 when one message came, and begins with one of them; otherwise 0, and what was kept is
 *   printed.
 */
int kept_messages_are_one_of(const char *const *starts, size_t start_count);

#endif // KEPT_MESSAGES_H
