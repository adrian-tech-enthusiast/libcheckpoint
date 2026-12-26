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
#define TEST_NEW_PATH TEST_PATH ".new"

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
 * The same as test_files_are(), for a file that can have zero bytes in it.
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
