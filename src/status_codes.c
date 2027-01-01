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
 * @file status_codes.c
 * @brief The sentence of each status.
 */

#include "../include/checkpoint_status_codes.h"

/** {@inheritdoc} */
const char* checkpoint_status_text(enum checkpoint_status status) {
  switch (status) {
    case CHECKPOINT_OK:
      return "It worked.";
    case CHECKPOINT_BAD_ARGUMENT:
      return "The call is wrong: an argument is missing, or has a value that is not allowed.";
    case CHECKPOINT_NO_MEMORY:
      return "There is not enough memory.";
    case CHECKPOINT_WRONG_FORM:
      return "The file is not the file of a run.";
    case CHECKPOINT_READ_FAILED:
      return "The system could not open or read the file.";
    case CHECKPOINT_WRITE_FAILED:
      return "The system could not write or delete the file.";
    case CHECKPOINT_CALLBACK_FAILED:
      return "The function that takes the parts refused one.";
    case CHECKPOINT_MISSING:
      return "There is no file to go on with.";
    case CHECKPOINT_ALREADY_THERE:
      return "There is a file already.";
    case CHECKPOINT_IN_USE:
      return "This program or another one has the file open.";
    case CHECKPOINT_NO_LOCKS:
      return "The drive gives no locks, and the run needs one.";
    case CHECKPOINT_OTHER_RUN:
      return "The file is from a run with other values.";
    case CHECKPOINT_REPLACED:
      return "The path does not lead to the file of this run any more.";
    case CHECKPOINT_INCOMPLETE:
      return "The run is not complete: parts are missing.";
    case CHECKPOINT_NO_ROOM:
      return "The array has no room for every missing part.";
    case CHECKPOINT_NOT_FINITE:
      return "A number of a part is NaN or infinite.";
    default:
      return "This number is no status of libcheckpoint.";
  }
}
