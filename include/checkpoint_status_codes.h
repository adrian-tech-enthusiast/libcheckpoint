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
 * @file checkpoint_status_codes.h
 * @brief All answers of libcheckpoint: how a call ended, the error with its parts and its
 *   sentence, and a sentence for each status.
 */

#ifndef CHECKPOINT_STATUS_CODES_H
#define CHECKPOINT_STATUS_CODES_H

#include <stddef.h>

/**
 * The room for a reason, with its closing zero byte. Of a name or a text of the file, a reason
 * shows the beginning.
 */
#define CHECKPOINT_REASON_SIZE 448

/**
 * The room for the sentence of an error, with its path and its line: what checkpoint_error_text()
 * writes.
 */
#define CHECKPOINT_ERROR_TEXT_SIZE 1024

/**
 * How a call ended.
 */
enum checkpoint_status {

  /**
   * It worked.
   */
  CHECKPOINT_OK = 0,

  /**
   * The call is wrong: a pointer that it needs is NULL, the run has a value that no file can
   * hold, or a part isn't one that can be added.
   */
  CHECKPOINT_BAD_ARGUMENT = 1,

  /**
   * There is not enough memory.
   */
  CHECKPOINT_NO_MEMORY = 2,

  /**
   * The file isn't one that the library has written: a line is no part of the run, or a zero byte
   * stands in it. For a line, the error has its number.
   */
  CHECKPOINT_WRONG_FORM = 3,

  /**
   * The system couldn't open or read the file, or can't say what stands at its path. The error
   * has the system's number.
   */
  CHECKPOINT_READ_FAILED = 4,

  /**
   * The system couldn't write, cut or delete the file. The error has the system's number.
   */
  CHECKPOINT_WRITE_FAILED = 5,

  /**
   * The function of the caller refused the cells of a part. The error has the line.
   */
  CHECKPOINT_CALLBACK_FAILED = 6,

  /**
   * There is no file to go on with. A new run can begin.
   */
  CHECKPOINT_MISSING = 7,

  /**
   * A file is there, and the call doesn't replace one. checkpoint_resume() goes on with it, and
   * checkpoint_overwrite() replaces it.
   */
  CHECKPOINT_ALREADY_THERE = 8,

  /**
   * This program or another one has the file open. The run is at work somewhere.
   */
  CHECKPOINT_IN_USE = 9,

  /**
   * The drive gives no locks, and the run needs one. A run with CHECKPOINT_LOCK_OPTIONAL goes on
   * there.
   */
  CHECKPOINT_NO_LOCKS = 10,

  /**
   * The file is from a run with other values. The reason of the error names the first one that
   * differs, with both texts. The file is as it was.
   */
  CHECKPOINT_OTHER_RUN = 11,

  /**
   * The path doesn't lead to the run's file any more: somebody has deleted, moved or replaced it.
   * What stands at the path is left alone.
   */
  CHECKPOINT_REPLACED = 12,

  /**
   * The run isn't complete: parts are missing. The file is kept, so that the run can go on.
   */
  CHECKPOINT_INCOMPLETE = 13,

  /**
   * More parts are missing than the array has room for. The call says how many there are, so the
   * program can call again with a larger array.
   */
  CHECKPOINT_NO_ROOM = 14,

  /**
   * A number of a part is NaN or infinite. Such a result mostly comes from a mistake of the
   * calculation, and str_parse_double() of libstr wouldn't read it again.
   */
  CHECKPOINT_NOT_FINITE = 15,
};

/**
 * What checkpoint_count() found. It has two good answers, so this enum has no value for "it
 * worked".
 */
enum checkpoint_count_status {

  /**
   * There is no file: no run was stopped.
   */
  CHECKPOINT_NO_FILE = 0,

  /**
   * The file of a run that was stopped.
   */
  CHECKPOINT_STOPPED_RUN = 1,

  /**
   * No answer: there may be a file, but nobody can say what it has. The error has the kind and
   * the reason.
   */
  CHECKPOINT_COUNT_FAILED = 2,
};

/**
 * What the library was doing with the file when it had to refuse. The sentence of the error begins
 * with it.
 */
enum checkpoint_step {

  /**
   * Nothing yet: the call is wrong, or there is not enough memory. The sentence is the reason
   * alone.
   */
  CHECKPOINT_STEP_NONE = 0,

  /**
   * It has looked at the file, and the file itself is the reason: "'run.txt' is from another
   * run: ...".
   */
  CHECKPOINT_STEP_CHECK = 1,

  /**
   * It wanted to start a new file, which has ".unfinished" behind its path until its first lines
   * are complete: "cannot start the '.unfinished' file of 'run.txt': ...".
   */
  CHECKPOINT_STEP_START = 2,

  /**
   * It wanted to open the file, or to lock it: "cannot open 'run.txt': ...".
   */
  CHECKPOINT_STEP_OPEN = 3,

  /**
   * It wanted to read the open file: "cannot read 'run.txt': ...".
   */
  CHECKPOINT_STEP_READ = 4,

  /**
   * It had read the file, and wanted to go on with it: "cannot go on with 'run.txt': its line 4
   * ...".
   */
  CHECKPOINT_STEP_GO_ON = 5,

  /**
   * It wanted to write or to cut the file, or to give a new one its name: "cannot write 'run.txt':
   * ...".
   */
  CHECKPOINT_STEP_WRITE = 6,

  /**
   * It looked at the end of the run whether the path still leads to the run's file: "cannot find
   * 'run.txt': ...".
   */
  CHECKPOINT_STEP_FIND = 7,

  /**
   * It wanted to finish the run: "cannot finish 'run.txt' with 2 of its 3 parts missing.".
   */
  CHECKPOINT_STEP_FINISH = 8,

  /**
   * It wanted to delete the file: "cannot delete 'run.txt': ...".
   */
  CHECKPOINT_STEP_DELETE = 9,
};

/**
 * Why a call was refused. A call that takes one fills it in every case: after a good answer the
 * status is CHECKPOINT_OK, the step is CHECKPOINT_STEP_NONE, the numbers are 0 and the reason is
 * the empty text.
 */
struct checkpoint_error {

  /**
   * The kind of the refusal. It is the status that the call gave, but for checkpoint_count() and
   * the calls that give a pointer, which have their kind here alone.
   *
   * @var enum checkpoint_status status.
   */
  enum checkpoint_status status;

  /**
   * What the library was doing.
   *
   * @var enum checkpoint_step step.
   */
  enum checkpoint_step step;

  /**
   * The line of the file that is wrong, from 1. The lines of the run's values count too. 0 when
   * the reason has no line.
   *
   * @var size_t line.
   */
  size_t line;

  /**
   * The number that the system gave when it refused, as errno has it. 0 when the system refused
   * nothing.
   *
   * @var int system_error.
   */
  int system_error;

  /**
   * What the sentence says behind the path and the line, without the point at its end: "has a part
   * for the second time", "is from another run: its 'seed' is '8', and not '7'", or the system's
   * own words. It ends with a zero byte.
   *
   * @var char reason[CHECKPOINT_REASON_SIZE].
   */
  char reason[CHECKPOINT_REASON_SIZE];
};

/**
 * Give the sentence for a status, for a message.
 *
 * It says the kind of a refusal. The sentence of an error says more.
 *
 * @param enum checkpoint_status status
 *   The status.
 *
 * @return const char*
 *   The sentence, in English, with a point at its end. It is a constant, so nobody frees it. A
 *   number that is no status gives a sentence that says so.
 */
const char* checkpoint_status_text(enum checkpoint_status status);

/**
 * Write the whole sentence of an error, such as "cannot go on with 'run.txt': its line 5 has a part
 * for the second time.". A program gives it to its log as it is.
 *
 * @param const struct checkpoint_error *error
 *   The error. NULL, and an error without a refusal, give the empty text.
 * @param const char *path
 *   The path of the run's file, as the call had it. Of a path with more than 450 bytes, the
 *   sentence shows the end, with the name of the file. A control character, such as a line break,
 *   is shown as a space. With NULL, the sentence says "the file" in place of the path.
 * @param char text_out[static CHECKPOINT_ERROR_TEXT_SIZE]
 *   Receives the sentence, which always fits and ends with a zero byte. It may be the memory of the
 *   path, which is read first.
 */
void checkpoint_error_text(const struct checkpoint_error *error, const char *path, char text_out[static CHECKPOINT_ERROR_TEXT_SIZE]);

#endif // CHECKPOINT_STATUS_CODES_H
