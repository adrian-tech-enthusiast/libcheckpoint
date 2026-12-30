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
 * @file test_files.c
 * @brief Writes and compares the files of the tests, without the memory of the library.
 */

/**
 * For the functions for descriptors, and for unlink(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <test.h>
#include "test_files.h"

/**
 * The largest descriptor that is looked at: far more than the tests have open.
 */
#define DESCRIPTOR_LIMIT 255

/** {@inheritdoc} */
void test_files_clear(void) {
  (void)unlink(TEST_PATH); // Mostly there is none.
  (void)unlink(TEST_NEW_PATH);
}

/** {@inheritdoc} */
int test_files_write(const char *text) {
  size_t length = strlen(text);
  return unit_test_write_file(TEST_PATH, text, length);
}

/** {@inheritdoc} */
int test_files_hold(const char *path, const char *expected) {
  size_t length = strlen(expected);
  return unit_test_file_holds(path, expected, length);
}

/**
 * Find the descriptor of an open file. When there are two, it is the later one: a stream comes
 * after the lock.
 *
 * @param const char *path
 *   The path of the file.
 *
 * @return int
 *   The descriptor; -1 when the program doesn't have the file open.
 */
static int find_descriptor(const char *path) {
  struct stat wanted;
  int descriptor = (stat(path, &wanted) == 0) ? DESCRIPTOR_LIMIT : STDERR_FILENO;
  for (; descriptor > STDERR_FILENO; descriptor--) {
    struct stat found;
    int status = fstat(descriptor, &found);
    if (status == 0 && found.st_ino == wanted.st_ino && found.st_dev == wanted.st_dev) {
      return descriptor;
    }
  }
  return -1;
}

/** {@inheritdoc} */
int test_files_fill_disk(struct full_disk *disk, const char *path) {
  *disk = (struct full_disk){.descriptor = find_descriptor(path), .kept_descriptor = -1};
  if (disk->descriptor < 0) {
    return 1;
  }

  // /dev/full takes nothing: each write ends as on a full disk.
  int full_descriptor = open("/dev/full", O_WRONLY);
  if (full_descriptor < 0) {
    return 1;
  }
  disk->kept_descriptor = dup(disk->descriptor);
  if (disk->kept_descriptor >= 0) {
    disk->descriptor = dup2(full_descriptor, disk->descriptor);
  }
  (void)close(full_descriptor); // Nothing was written.
  return (disk->kept_descriptor < 0 || disk->descriptor < 0) ? 1 : 0;
}

/** {@inheritdoc} */
void test_files_empty_disk(const struct full_disk *disk) {
  if (disk->kept_descriptor < 0) {
    return;
  }
  (void)dup2(disk->kept_descriptor, disk->descriptor); // The test notices when it didn't work.
  (void)close(disk->kept_descriptor); // The first one is still open.
}

/**
 * Print what the run's file holds, without what stands behind a zero byte in a line.
 */
static void print_file(void) {
  char line[256];
  FILE *stream = fopen(TEST_PATH, "rb");
  if (stream == NULL) {
    printf("There is no '%s'.\n", TEST_PATH);
    return;
  }
  printf("The file holds:\n");
  while (fgets(line, sizeof(line), stream) != NULL) {
    printf("%s", line);
  }
  printf("\n");
  (void)fclose(stream); // It was only read.
}

/** {@inheritdoc} */
int test_files_are(const char *expected) {
  size_t length = (expected == NULL) ? 0 : strlen(expected);
  return test_files_are_bytes(expected, length);
}

/** {@inheritdoc} */
int test_files_are_bytes(const char *expected, size_t expected_length) {
  if (unit_test_file_exists(TEST_NEW_PATH) != 0) {
    printf("There is still '%s'.\n", TEST_NEW_PATH);
    return 0;
  }
  int is_right = (expected == NULL) ? unit_test_file_exists(TEST_PATH) == 0 : unit_test_file_holds(TEST_PATH, expected, expected_length);
  if (is_right == 0) {
    print_file();
  }
  return is_right;
}

/** {@inheritdoc} */
int test_files_report(const char *subject, int wrong_count, const char *expected, const char *name) {
  int is_right = test_files_are(expected);
  if (wrong_count != 0) {
    printf("%d things were wrong before the look at the file.\n", wrong_count);
  }
  return unit_test_report(subject, wrong_count == 0 && is_right != 0, name);
}
