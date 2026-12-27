/**
 * @file test_files.h
 * @brief Writes and compares the files of the tests, without the memory of the library.
 */

#ifndef TEST_FILES_H
#define TEST_FILES_H

#include <stddef.h>

/**
 * The folder of the tests, in the folder in which they run, and the files in it.
 */
#define TEST_FOLDER "build/checkpoint-test"
#define TEST_PATH TEST_FOLDER "/run.txt"
#define TEST_NEW_PATH TEST_PATH ".unfinished"

/**
 * A disk that is full for one open file, see test_files_fill_disk().
 */
struct full_disk {

  /**
   * The descriptor of the open file, which leads to the full disk.
   *
   * @var int descriptor.
   */
  int descriptor;

  /**
   * A second descriptor, which still leads to the file.
   *
   * @var int kept_descriptor.
   */
  int kept_descriptor;
};

/**
 * Make the folder of the tests, without files in it.
 *
 * @return int
 *   0 on success; otherwise 1.
 */
int test_files_prepare(void);

/**
 * Write the run's file.
 *
 * @param const char *text
 *   What it holds.
 *
 * @return int
 *   0 on success; otherwise 1.
 */
int test_files_write(const char *text);

/**
 * Write the run's file, also with zero bytes in it.
 *
 * @param const char *bytes
 *   What it holds.
 * @param size_t length
 *   How many bytes these are.
 *
 * @return int
 *   0 on success; otherwise 1.
 */
int test_files_write_bytes(const char *bytes, size_t length);

/**
 * Write a file at another path.
 *
 * @param const char *path
 *   The path.
 * @param const char *text
 *   What the file holds.
 *
 * @return int
 *   0 on success; otherwise 1.
 */
int test_files_write_to(const char *path, const char *text);

/**
 * Tell whether the file at a path has the expected text.
 *
 * @param const char *path
 *   The path.
 * @param const char *expected
 *   The text.
 *
 * @return int
 *   1 when it has; otherwise 0.
 */
int test_files_hold(const char *path, const char *expected);

/**
 * Let the disk be full for a file that the program has open. The part that the stream of the
 * file still holds isn't written then either.
 *
 * @param struct full_disk *disk
 *   Receives what test_files_empty_disk() needs.
 * @param const char *path
 *   The path of the open file.
 *
 * @return int
 *   0 on success; otherwise 1, and the disk is as it was.
 */
int test_files_fill_disk(struct full_disk *disk, const char *path);

/**
 * Let the disk have room again.
 *
 * @param const struct full_disk *disk
 *   What test_files_fill_disk() gave. After a failure, nothing happens.
 */
void test_files_empty_disk(const struct full_disk *disk);

/**
 * Tell whether the run's file has the expected text, and whether nothing is left of the
 * name that a new file has at first.
 *
 * @param const char *expected
 *   The text; NULL when the file must not be there.
 *
 * @return int
 *   1 when both are right; otherwise 0, and the difference is printed.
 */
int test_files_are(const char *expected);

/**
 * Tell the same as test_files_are(), for a file that can have zero bytes in it.
 *
 * @param const char *expected
 *   The bytes; NULL when the file must not be there.
 * @param size_t expected_length
 *   How many they are.
 *
 * @return int
 *   1 when both are right; otherwise 0, and the difference is printed.
 */
int test_files_are_bytes(const char *expected, size_t expected_length);

/**
 * Report a check that ends with a look at the run's file, by test_files_are().
 *
 * @param const char *subject
 *   The function that was checked.
 * @param int wrong_count
 *   How many things were wrong before this look.
 * @param const char *expected
 *   The text of the file; NULL when it must not be there.
 * @param const char *name
 *   Which check it is, without a full stop.
 *
 * @return int
 *   0 when nothing was wrong, and the file is right; otherwise 1.
 */
int test_files_report(const char *subject, int wrong_count, const char *expected, const char *name);

#endif // TEST_FILES_H
