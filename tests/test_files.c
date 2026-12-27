/**
 * @file test_files.c
 * @brief Writes and compares the files of the tests, without the memory of the library.
 */

/**
 * For mkdir() and unlink(), which C11 doesn't have.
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
 * The largest descriptor that is looked at: far more than the tests have open.
 */
#define DESCRIPTOR_LIMIT 255

/** {@inheritdoc} */
int test_files_prepare(void) {
  // The folder of the build is there already, unless DEV_PREFIX leaves it out.
  (void)mkdir("build", 0777);
  int status = mkdir(TEST_FOLDER, 0777);
  if (status != 0 && errno != EEXIST) {
    return 1;
  }
  (void)unlink(TEST_PATH); // Mostly there is none.
  (void)unlink(TEST_NEW_PATH);
  return 0;
}

/**
 * Write a file.
 *
 * @param const char *path
 *   Its path.
 * @param const char *bytes
 *   What it holds.
 * @param size_t length
 *   How many bytes these are.
 *
 * @return int
 *   0 on success; otherwise 1.
 */
static int write_file(const char *path, const char *bytes, size_t length) {
  FILE *stream = fopen(path, "wb");
  if (stream == NULL) {
    return 1;
  }
  size_t written_length = fwrite(bytes, 1, length, stream);
  int close_status = fclose(stream);
  return (written_length == length && close_status == 0) ? 0 : 1;
}

/** {@inheritdoc} */
int test_files_write_bytes(const char *bytes, size_t length) {
  return write_file(TEST_PATH, bytes, length);
}

/** {@inheritdoc} */
int test_files_write_to(const char *path, const char *text) {
  size_t length = strlen(text);
  return write_file(path, text, length);
}

/** {@inheritdoc} */
int test_files_hold(const char *path, const char *expected) {
  static char text[FILE_TEXT_SIZE];
  FILE *stream = fopen(path, "rb");
  if (stream == NULL) {
    return 0;
  }
  size_t length = fread(text, 1, sizeof(text), stream);
  (void)fclose(stream); // It was only read.
  size_t expected_length = strlen(expected);
  return length == expected_length && memcmp(text, expected, length) == 0;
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
  (void)close(disk->kept_descriptor);                  // The first one is still open.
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
  if (stream == NULL || expected == NULL) {
    if (stream != NULL) {
      (void)fclose(stream);
    }
    return stream == NULL && expected == NULL;
  }
  size_t length = fread(text, 1, sizeof(text) - 1, stream);
  (void)fclose(stream);
  int is_same = length == expected_length && memcmp(text, expected, length) == 0;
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
  return unit_test_report(subject, wrong_count == 0 && is_right != 0, name);
}
