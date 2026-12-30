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
 * @brief Replaces six functions of libfile, and fseek(), so that a test can let them fail, or
 *   let another program do something in the middle of a call.
 */

#ifndef PLANNED_CALLS_H
#define PLANNED_CALLS_H

#include <stddef.h>
#include <stdio.h>

/**
 * What another program does. It returns how many things were wrong with it.
 */
typedef int (*other_program_function)(void);

/**
 * What happens with the calls of a test. A field that is 0 or NULL changes nothing.
 */
struct call_plan {

  /**
   * The call of file_lock() that the next two fields are about, from 1.
   *
   * @var size_t lock_number.
   */
  size_t lock_number;

  /**
   * What another program does just before that call.
   *
   * @var other_program_function program.
   */
  other_program_function program;

  /**
   * The error of file_lock(), from that call on.
   *
   * @var int lock_error.
   */
  int lock_error;

  /**
   * What another program does just after the first call of file_update(), which looks for a
   * file.
   *
   * @var other_program_function look_program.
   */
  other_program_function look_program;

  /**
   * The call of fseek() that the next two fields are about, from 1. The first one asks whether
   * the file is a pipe. To read the file, the second one goes to its end, and the third one
   * back.
   *
   * @var size_t seek_number.
   */
  size_t seek_number;

  /**
   * What another program does just before that call.
   *
   * @var other_program_function seek_program.
   */
  other_program_function seek_program;

  /**
   * The error of that call.
   *
   * @var int seek_error.
   */
  int seek_error;

  /**
   * The error of file_draft_finish_open(): the file doesn't get its name.
   *
   * @var int name_error.
   */
  int name_error;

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
   * How often file_lock() was called.
   *
   * @var size_t lock_count.
   */
  size_t lock_count;

  /**
   * How often file_update() was called.
   *
   * @var size_t look_count.
   */
  size_t look_count;

  /**
   * How often fseek() was called.
   *
   * @var size_t seek_count.
   */
  size_t seek_count;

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
   * @var int wrong_count.
   */
  int wrong_count;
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

/**
 * Lock a file for another program, without a plan and without counting it.
 *
 * @param FILE *stream
 *   The open file.
 *
 * @return int
 *   What file_lock() gives.
 */
int planned_calls_lock_for_other(FILE *stream);

#endif // PLANNED_CALLS_H
