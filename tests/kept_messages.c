/**
 * @file kept_messages.c
 * @brief Keeps the messages of the library, so that a test can compare them.
 */

#include <stdio.h>
#include <string.h>
#include <logger_recorder.h>
#include "kept_messages.h"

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
  int is_same = strcmp(kept_text, expected) == 0;
  if (is_same == 0) {
    printf("These messages came:\n%sThese were expected:\n%s", kept_text, expected);
  }
  int stop_status = logger_recorder_stop(&recorder);
  return is_same && stop_status == 0;
}

/** {@inheritdoc} */
size_t kept_messages_count(void) {
  size_t count = 0;
  const char *kept_text = logger_recorder_take(&recorder);
  for (const char *line_end = strchr(kept_text, '\n'); line_end != NULL; line_end = strchr(&line_end[1], '\n')) {
    count++;
  }
  (void)logger_recorder_stop(&recorder); // A recorder that doesn't run gives a message of its own.
  return count;
}
