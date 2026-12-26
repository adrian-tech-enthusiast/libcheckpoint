/**
 * @file kept_messages.c
 * @brief Keeps the messages of the library for a test.
 */

#include <stdio.h>
#include <string.h>
#include <logger.h>
#include "kept_messages.h"

/**
 * The room for the messages of one test.
 */
#define KEPT_SIZE 4096

/**
 * The messages, and their length together.
 */
static char kept_text[KEPT_SIZE];
static size_t kept_length;

/**
 * Keep a message: a logger_write_function.
 *
 * @param const struct logger_message *message
 *   The message.
 * @param void *context
 *   Not used.
 *
 * @return int
 *   0 when it fits; otherwise 1.
 */
static int keep_message(const struct logger_message *message, void *context) {
  (void)context;
  size_t room = KEPT_SIZE - kept_length;
  int length = snprintf(&kept_text[kept_length], room, "%d %s %s%s\n", (int)message->level, message->source, message->text, (message->is_cut_off != 0) ? " (cut off)" : "");
  if ((length < 0) || ((size_t)length >= room)) {
    return 1;
  }
  kept_length += (size_t)length;
  return 0;
}

/**
 * Where liblogger sends the messages.
 */
static const struct logger_destination kept_destination = {.write_message = keep_message, .context = NULL, .lowest_level = LOGGER_DEBUG};

/** {@inheritdoc} */
int kept_messages_start(void) {
  kept_text[0] = '\0';
  kept_length = 0;
  return logger_add(&kept_destination);
}

/** {@inheritdoc} */
int kept_messages_are(const char *expected) {
  int remove_status = logger_remove(&kept_destination);
  int order = strcmp(kept_text, expected);
  if ((remove_status != 0) || (order != 0)) {
    printf("These messages came:\n%sThese were expected:\n%s", kept_text, expected);
    return 0;
  }
  return 1;
}
