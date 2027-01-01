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
 * @file planned_calls.h
 * @brief Replaces eight functions of libfile, so that a test can let them fail, or let another
 *   program do something in the middle of a call.
 */

#ifndef PLANNED_CALLS_H
#define PLANNED_CALLS_H

#include <stdbool.h>
#include <stddef.h>
#include <file_status_codes.h>

/**
 * What another program does. It returns how many things were wrong with it.
 */
typedef size_t (*other_program_function)(void);

/**
 * What happens with the calls of a test. A field that is 0 or NULL changes nothing.
 */
struct call_plan {

  /**
   * What another program does just before file_update_locked() opens the file.
   *
   * @var other_program_function lock_program.
   */
  other_program_function lock_program;

  /**
   * What file_update_locked() answers for a file that is there, and then it opens none. With
   * FILE_OK, it opens the file.
   *
   * @var enum file_status lock_status.
   */
  enum file_status lock_status;

  /**
   * The number of the system that comes with that answer.
   *
   * @var int lock_error.
   */
  int lock_error;

  /**
   * What another program does just after file_update_locked(), which looks for a file.
   *
   * @var other_program_function look_program.
   */
  other_program_function look_program;

  /**
   * Whether file_draft_has_lock() says that the drive gave none.
   *
   * @var bool is_draft_unlocked.
   */
  bool is_draft_unlocked;

  /**
   * What another program does just before file_read_rest() reads the file.
   *
   * @var other_program_function read_program.
   */
  other_program_function read_program;

  /**
   * The error of file_read_rest().
   *
   * @var int read_error.
   */
  int read_error;

  /**
   * The error of file_draft_finish_open(): the file doesn't get its name.
   *
   * @var int name_error.
   */
  int name_error;

  /**
   * The error of file_draft_finish_open() for a folder that can't be brought to the disk: the file
   * has its name, and is open.
   *
   * @var int folder_error.
   */
  int folder_error;

  /**
   * The error of file_cut().
   *
   * @var int cut_error.
   */
  int cut_error;

  /**
   * The error of file_delete(). The file stays.
   *
   * @var int delete_error.
   */
  int delete_error;

  /**
   * The error of file_close(). The file is closed all the same.
   *
   * @var int close_error.
   */
  int close_error;
};

/**
 * What came of a plan.
 */
struct call_report {

  /**
   * How often file_update_locked() was called.
   *
   * @var size_t lock_count.
   */
  size_t lock_count;

  /**
   * How often file_update() was called, which opens a file without a lock.
   *
   * @var size_t plain_count.
   */
  size_t plain_count;

  /**
   * How often a file was given its name or deleted while it wasn't locked.
   *
   * @var size_t unlocked_count.
   */
  size_t unlocked_count;

  /**
   * How often a file was given its name before it was on the disk.
   *
   * @var size_t unsynced_count.
   */
  size_t unsynced_count;

  /**
   * How many things were wrong with the other program.
   *
   * @var size_t wrong_count.
   */
  size_t wrong_count;
};

/**
 * Plan the next calls, and count them from 0.
 *
 * @param struct call_plan plan
 *   The plan.
 */
void planned_calls_start(struct call_plan plan);

/**
 * End the plan: every later call is libfile's own.
 *
 * @return struct call_report
 *   What came of it.
 */
struct call_report planned_calls_stop(void);

#endif // PLANNED_CALLS_H
