/**
 * @file test_files.c
 * @brief Writes and compares the files of the tests, without the memory of the library.
 */

/**
 * For fcntl(), mkdir() and unlink(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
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

/**
 * More descriptors than the tests have open. The first three are the standard streams.
 */
#define DESCRIPTOR_LIMIT 1024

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
int test_files_write_bytes(const char *bytes, size_t length) {
  FILE *stream = fopen(TEST_PATH, "wb");
  if (stream == NULL) {
    return 1;
  }
  size_t written_length = fwrite(bytes, 1, length, stream);
  int close_status = fclose(stream);
  return ((written_length == length) && (close_status == 0)) ? 0 : 1;
}

/** {@inheritdoc} */
int test_files_open_descriptor_count(void) {
  // The lowest free descriptor alone would miss a file left open above a descriptor that is closed afterwards, so each number is asked about.
  int count = 0;
  for (int descriptor = 0; descriptor < DESCRIPTOR_LIMIT; descriptor++) {
    errno = 0;
    int flags = fcntl(descriptor, F_GETFD);
    if (flags >= 0) {
      count++;
    } else if (errno != EBADF) {
      return -1;
    } else {
      // A closed descriptor: nothing to count.
    }
  }
  return count;
}

/** {@inheritdoc} */
int test_files_file_stayed_open(int before_count, int after_count) {
  // A failed measurement can't prove that nothing stayed open.
  return ((before_count < 0) || (after_count < 0) || (before_count != after_count)) ? 1 : 0;
}

/** {@inheritdoc} */
int test_files_write(const char *text) {
  size_t length = strlen(text);
  return test_files_write_bytes(text, length);
}

/** {@inheritdoc} */
int test_files_are(const char *expected) {
  size_t length = (expected == NULL) ? 0 : strlen(expected);
  return test_files_are_bytes(expected, length);
}

/** {@inheritdoc} */
int test_files_are_bytes(const char *expected, size_t expected_length) {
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
  int is_same = (length == expected_length) && (memcmp(text, expected, length) == 0);
  if (is_same == 0) {
    text[length] = '\0';
    printf("The file holds %zu bytes, up to the first zero:\n%s\n", length, text);
  }
  return is_same;
}

/** {@inheritdoc} */
int test_files_report(const char *subject, int wrong_count, const char *expected, const char *name) {
  int is_right = test_files_are(expected);
  if (wrong_count != 0) {
    printf("%d things were wrong before the look at the file.\n", wrong_count);
  }
  return unit_test_report(subject, (wrong_count == 0) && (is_right != 0), name);
}
