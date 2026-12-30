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
 * @file kept_messages.c
 * @brief Keeps the messages of the library, so that a test can compare them.
 */

#include <stdio.h>
#include <string.h>
#include <logger_recorder.h>
#include "kept_messages.h"

/**
 * The room for the messages of a list.
 */
#define LIST_SIZE 2048

/**
 * The recorder of the test that runs.
 */
static struct logger_recorder recorder;

/** {@inheritdoc} */
int kept_messages_start(void) {
  return logger_recorder_start(&recorder);
}

/** {@inheritdoc} */
int kept_messages_are(const char *expected) {
  const char *kept_text = logger_recorder_take(&recorder);
  int is_same = (strcmp(kept_text, expected) == 0);
  if (is_same == 0) {
    printf("These messages came:\n%sThese were expected:\n%s", kept_text, expected);
  }
  int stop_status = logger_recorder_stop(&recorder);
  return is_same != 0 && stop_status == 0;
}

/** {@inheritdoc} */
int kept_messages_are_reasons(const char *const *reasons, size_t reason_count) {
  char expected[LIST_SIZE] = "";
  size_t length = 0;
  for (size_t i = 0; i < reason_count; i++) {
    int message_length = snprintf(&expected[length], sizeof(expected) - length, MESSAGE_START "%s\n", reasons[i]);
    length += (size_t)message_length;
  }
  return kept_messages_are(expected);
}

/** {@inheritdoc} */
int kept_messages_are_one_of(const char *const *starts, size_t start_count) {
  const char *kept_text = logger_recorder_take(&recorder);
  const char *line_end = strchr(kept_text, '\n');
  int is_one_message = line_end != NULL && line_end[1] == '\0';
  int is_known = 0;
  for (size_t i = 0; i < start_count && is_known == 0; i++) {
    char expected[LIST_SIZE];
    (void)snprintf(expected, sizeof(expected), MESSAGE_START "%s", starts[i]); // Each one is shorter.
    size_t length = strlen(expected);
    is_known = (strncmp(kept_text, expected, length) == 0);
  }
  if (is_one_message == 0 || is_known == 0) {
    printf("One message was expected, with a reason of the list. These came:\n%s", kept_text);
  }
  int stop_status = logger_recorder_stop(&recorder);
  return is_one_message != 0 && is_known != 0 && stop_status == 0;
}
