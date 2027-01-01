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
 * @file watched_lock.h
 * @brief Watches the lock of a run: whether it is made and freed, and whether a part is written
 *   while nobody has it.
 */

#ifndef WATCHED_LOCK_H
#define WATCHED_LOCK_H

#include <stdbool.h>
#include <stddef.h>

/**
 * What the watching saw.
 */
struct lock_report {

  /**
   * How many locks were made.
   *
   * @var size_t made_count.
   */
  size_t made_count;

  /**
   * How many locks were freed.
   *
   * @var size_t freed_count.
   */
  size_t freed_count;

  /**
   * How often a lock was taken.
   *
   * @var size_t taken_count.
   */
  size_t taken_count;

  /**
   * How often a lock was given back.
   *
   * @var size_t returned_count.
   */
  size_t returned_count;

  /**
   * How often a part was written while nobody had the lock.
   *
   * @var size_t open_write_count.
   */
  size_t open_write_count;
};

/**
 * Count from 0 from now on.
 *
 * @param bool is_refused
 *   Whether the system refuses each new lock.
 */
void watched_lock_start(bool is_refused);

/**
 * Give what was seen, and refuse no lock any more.
 *
 * @return struct lock_report
 *   The numbers.
 */
struct lock_report watched_lock_stop(void);

#endif // WATCHED_LOCK_H
