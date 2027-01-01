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
 * @file checked_files.h
 * @brief Writes and compares the files of the tests, without the memory of the library.
 */

#ifndef CHECKED_FILES_H
#define CHECKED_FILES_H

#include <stdbool.h>
#include <stddef.h>

/**
 * The run's file, and the name that a new one has at first. Both stand in the folder of the
 * tests, in which the program runs.
 */
#define TEST_PATH "run.txt"
#define TEST_NEW_PATH TEST_PATH ".unfinished"

/**
 * A disk that is full for one open file, see checked_files_fill_disk().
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
 * Take the run's file away, and the one that a new run writes at first.
 */
void checked_files_clear(void);

/**
 * Write the run's file.
 *
 * @param const char *text
 *   What it holds.
 *
 * @return size_t
 *   0 on success; otherwise 1.
 */
size_t checked_files_write(const char *text);

/**
 * Tell whether the file at a path has the expected text.
 *
 * @param const char *path
 *   The path.
 * @param const char *expected
 *   The text.
 *
 * @return bool
 *   True when it has.
 */
bool checked_files_hold(const char *path, const char *expected);

/**
 * Let the disk be full for a file that the program has open. The part that the stream of the
 * file still holds isn't written then either.
 *
 * @param struct full_disk *disk
 *   Receives what checked_files_empty_disk() needs.
 * @param const char *path
 *   The path of the open file.
 *
 * @return size_t
 *   0 on success; otherwise 1, and the disk is as it was.
 */
size_t checked_files_fill_disk(struct full_disk *disk, const char *path);

/**
 * Let the disk have room again.
 *
 * @param const struct full_disk *disk
 *   What checked_files_fill_disk() gave. After a failure, nothing happens.
 */
void checked_files_empty_disk(const struct full_disk *disk);

/**
 * Tell whether the run's file has the expected text, and whether nothing is left of the
 * name that a new file has at first.
 *
 * @param const char *expected
 *   The text; NULL when the file must not be there.
 *
 * @return bool
 *   True when both are right; otherwise false, and the difference is printed.
 */
bool checked_files_are(const char *expected);

/**
 * Tell the same as checked_files_are(), for a file that can have zero bytes in it.
 *
 * @param const char *expected
 *   The bytes; NULL when the file must not be there.
 * @param size_t expected_length
 *   How many they are.
 *
 * @return bool
 *   True when both are right; otherwise false, and the difference is printed.
 */
bool checked_files_are_bytes(const char *expected, size_t expected_length);

/**
 * Report a check that ends with a look at the run's file, by checked_files_are().
 *
 * @param const char *subject
 *   The function that was checked.
 * @param size_t wrong_count
 *   How many things were wrong before this look.
 * @param const char *expected
 *   The text of the file; NULL when it must not be there.
 * @param const char *name
 *   Which check it is, without a full stop.
 *
 * @return size_t
 *   0 when nothing was wrong, and the file is right; otherwise 1.
 */
size_t checked_files_report(const char *subject, size_t wrong_count, const char *expected, const char *name);

#endif // CHECKED_FILES_H
