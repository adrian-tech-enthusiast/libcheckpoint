/**
 * @file planned_calls.h
 * @brief Replaces five functions of libfile, so that a test can let them fail, or let another
 *   program do something just before.
 */

#ifndef PLANNED_CALLS_H
#define PLANNED_CALLS_H

#include <stddef.h>
#include <stdio.h>

/**
 * What another program does. It returns 0 when that worked.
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
   * How often the other program failed.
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
