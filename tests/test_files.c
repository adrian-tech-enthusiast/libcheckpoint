/**
 * @file test_files.c
 * @brief Writes and compares the files of the tests, without the memory of the library.
 */

/**
 * For mkdir() and unlink(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <test.h>
#include "test_files.h"

/**
 * The room for the text of a file.
 */
#define FILE_TEXT_SIZE 65536

/** {@inheritdoc} */
int test_files_prepare(void) {
  // The folder of the build is there already, unless DEV_PREFIX leaves it out.
  (void)mkdir("build", 0777);
  int status = mkdir(TEST_FOLDER, 0777);
  if ((status != 0) && (errno != EEXIST)) {
    return 1;
  }
  (void)unlink(TEST_PATH); // Mostly there is none.
  (void)unlink(TEST_NEW_PATH);
  return 0;
}

/** {@inheritdoc} */
int test_files_write(const char *text) {
  FILE *stream = fopen(TEST_PATH, "wb");
  if (stream == NULL) {
    return 1;
  }
  int put_status = fputs(text, stream);
  int close_status = fclose(stream);
  return ((put_status >= 0) && (close_status == 0)) ? 0 : 1;
}

/** {@inheritdoc} */
int test_files_are(const char *expected) {
  static char text[FILE_TEXT_SIZE];
  FILE *new_stream = fopen(TEST_NEW_PATH, "rb");
  if (new_stream != NULL) {
    (void)fclose(new_stream);
    printf("There is still '%s'.\n", TEST_NEW_PATH);
    return 0;
  }
  FILE *stream = fopen(TEST_PATH, "rb");
  if ((stream == NULL) || (expected == NULL)) {
    if (stream != NULL) {
      (void)fclose(stream);
    }
    return (stream == NULL) && (expected == NULL);
  }
  size_t length = fread(text, 1, sizeof(text) - 1, stream);
  (void)fclose(stream);
  text[length] = '\0';
  int order = strcmp(text, expected);
  if (order != 0) {
    printf("The file holds:\n%s", text);
  }
  return (order == 0) ? 1 : 0;
}

/** {@inheritdoc} */
int test_files_report(const char *subject, int wrong_count, const char *expected, const char *name) {
  int is_right = test_files_are(expected);
  if (wrong_count != 0) {
    printf("%d things were wrong before the look at the file.\n", wrong_count);
  }
  return unit_test_report(subject, (wrong_count == 0) && (is_right != 0), name);
}
