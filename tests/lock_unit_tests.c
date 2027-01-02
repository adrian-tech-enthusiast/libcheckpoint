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
 * @file lock_unit_tests.c
 * @brief Tests that only one program at a time has the file of a run.
 */

/**
 * For fileno(), fork(), kill(), pause(), pipe(), symlink(), unlink() and waitpid(), which C11
 * doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/file.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <file_status_codes.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "lock_unit_tests.h"
#include "planned_calls.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * The file of a run that was stopped, and that of another program, which is longer.
 */
#define STOPPED_TEXT SHORT_LINE "1,a\n"
#define OTHER_TEXT SHORT_LINE "0,other\n2,other\n"

/**
 * The refusals of a file that somebody has already, of one that another file has replaced, and of
 * one that gets no lock.
 */
static const struct expected_error in_use = {CHECKPOINT_IN_USE, CHECKPOINT_STEP_CHECK, 0, 0, "'" TEST_PATH "' is in use by this program or another one."};
static const struct expected_error taken_away = {CHECKPOINT_REPLACED, CHECKPOINT_STEP_CHECK, 0, 0, "'" TEST_PATH "' was taken away while it was opened. Try again."};
static const struct expected_error no_locks = {CHECKPOINT_NO_LOCKS, CHECKPOINT_STEP_CHECK, 0, 0, "'" TEST_PATH "' can't be locked, because its drive gives no locks. Another program that uses it isn't noticed."};

/**
 * Opens a run in one of the three ways. checkpoint_create() and checkpoint_overwrite() have this
 * form too.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return struct checkpoint*
 *   The open file, which the caller closes; NULL when it was refused.
 */
typedef struct checkpoint* (*open_run_function)(const struct checkpoint_run *run, struct checkpoint_error *error);

/**
 * Go on with a run, whatever the cells of its parts are: an open_run_function.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param struct checkpoint_error *error
 *   Receives the parts of a refusal. It may be NULL.
 *
 * @return struct checkpoint*
 *   The open file; NULL when it was refused.
 */
static struct checkpoint* resume_run(const struct checkpoint_run *run, struct checkpoint_error *error) {
  return checkpoint_resume(run, test_run_take_any, NULL, error);
}

/**
 * Try to open the tests' run, which has to be refused.
 *
 * @param open_run_function open_run
 *   How it is opened.
 * @param const struct expected_error *expected
 *   The refusal.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t refuse_run(open_run_function open_run, const struct expected_error *expected) {
  struct checkpoint_error error = test_errors_spoil();
  size_t wrong_count = (open_run(&short_run, &error) != NULL);
  return wrong_count + !test_errors_has(&error, TEST_PATH, expected);
}

/**
 * Try to start a run whose file is in use, to replace the file, and to go on with it.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t refuse_all(void) {
  size_t wrong_count = refuse_run(checkpoint_create, &in_use);
  wrong_count += refuse_run(checkpoint_overwrite, &in_use);
  return wrong_count + refuse_run(resume_run, &in_use);
}

/**
 * Write a file with the name that a new one has at first, and the run's own file.
 *
 * @param const char *new_text
 *   What the first one holds; NULL for no such file.
 * @param const char *text
 *   What the run's file holds; NULL for no such file.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t write_files(const char *new_text, const char *text) {
  size_t wrong_count = 0;
  checked_files_clear();
  if (new_text != NULL) {
    wrong_count += checked_files_write(new_text);
    wrong_count += (rename(TEST_PATH, TEST_NEW_PATH) != 0);
  }
  if (text != NULL) {
    wrong_count += checked_files_write(text);
  }
  return wrong_count;
}

/**
 * A way to have the file.
 */
struct first_start {

  /**
   * The name of the check.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * How the run is opened.
   *
   * @var open_run_function open_run.
   */
  open_run_function open_run;

  /**
   * What the file has before; NULL when there is none.
   *
   * @var const char *earlier_text.
   */
  const char *earlier_text;

  /**
   * What the file has once the run is open.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * What the file has with part 0.
   *
   * @var const char *later_text.
   */
  const char *later_text;
};

/**
 * The three ways.
 */
static const struct first_start first_starts[] = {
  {"a run that goes on", resume_run, STOPPED_TEXT, STOPPED_TEXT, STOPPED_TEXT "0,b\n"},
  {"a new run", checkpoint_create, NULL, SHORT_LINE, SHORT_LINE "0,b\n"},
  {"a new run in the place of an earlier one", checkpoint_overwrite, STOPPED_TEXT, SHORT_LINE, SHORT_LINE "0,b\n"},
};

/**
 * The cells of part 0.
 */
static const char *const first_cells[] = {"b"};

/**
 * Add each part that a run still misses, and finish the run.
 *
 * @param struct checkpoint *checkpoint
 *   The open file, which is closed.
 *
 * @return size_t
 *   The number of things that were wrong.
 */
static size_t complete_run(struct checkpoint *checkpoint) {
  static const char *const cells[] = {"c"};
  size_t wrong_count = 0;
  for (size_t part = 0; part < SHORT_PART_COUNT; part++) {
    if (!checkpoint_has_part(checkpoint, part)) {
      wrong_count += (checkpoint_add(checkpoint, part, cells, 1, NULL) != CHECKPOINT_OK);
    }
  }
  return wrong_count + (checkpoint_finish(&checkpoint, NULL) != CHECKPOINT_OK);
}

/**
 * Start the run a second time while its file is open. The lock ends with the close, and the end
 * of the run deletes the file under a lock.
 *
 * @param const struct first_start *first
 *   How the file was opened the first time.
 * @param enum checkpoint_lock lock
 *   Whether the first run needs its lock. On a drive that has locks, it gets one in both cases.
 * @param const char *subject
 *   What the check is about.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_second_start(const struct first_start *first, enum checkpoint_lock lock, const char *subject) {
  struct checkpoint_run run = short_run;
  run.lock = lock;
  size_t wrong_count = write_files(NULL, first->earlier_text);
  planned_calls_start((struct call_plan){.lock_error = 0});
  struct checkpoint *checkpoint = first->open_run(&run, NULL);
  wrong_count += refuse_all();
  wrong_count += !checked_files_are(first->text);
  wrong_count += (checkpoint_add(checkpoint, 0, first_cells, 1, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);

  struct checkpoint *next_checkpoint = test_run_resume_short(NULL);
  wrong_count += (next_checkpoint == NULL);
  wrong_count += !checked_files_are(first->later_text);
  wrong_count += complete_run(next_checkpoint);
  struct call_report report = planned_calls_stop();
  wrong_count += report.unlocked_count != 0 || report.plain_count != 0;
  return checked_files_report(subject, wrong_count, NULL, first->name);
}

/**
 * Start a run on a drive that has no locks, and that the run may use without one.
 *
 * @param const struct first_start *first
 *   How the file is opened.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_drive_without_locks(const struct first_start *first) {
  struct checkpoint_run run = short_run;
  run.lock = CHECKPOINT_LOCK_OPTIONAL;
  size_t wrong_count = write_files(NULL, first->earlier_text);
  planned_calls_start((struct call_plan){.lock_status = FILE_NO_LOCKS, .lock_error = ENOLCK, .is_draft_unlocked = true});
  struct checkpoint_error error = test_errors_spoil();
  struct checkpoint *checkpoint = first->open_run(&run, &error);
  wrong_count += !test_errors_is_clear(&error);
  wrong_count += (checkpoint_add(checkpoint, 0, first_cells, 1, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  struct call_report report = planned_calls_stop();

  // Only an earlier file is opened without its lock. The new one has asked its draft.
  size_t earlier_count = (first->earlier_text == NULL) ? 0 : 1;
  wrong_count += report.lock_count != 1 || report.plain_count != earlier_count;
  return checked_files_report("a drive without locks, and a run that goes without one", wrong_count, first->later_text, first->name);
}

/**
 * Start a run that needs a lock on a drive that has none. It is refused, and the files are as they
 * were.
 *
 * @param const struct first_start *first
 *   How the file is opened.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_needed_lock(const struct first_start *first) {
  size_t wrong_count = write_files(NULL, first->earlier_text);
  planned_calls_start((struct call_plan){.lock_status = FILE_NO_LOCKS, .lock_error = ENOLCK, .is_draft_unlocked = true});
  wrong_count += refuse_run(first->open_run, &no_locks);
  struct call_report report = planned_calls_stop();
  wrong_count += (report.plain_count != 0);
  return checked_files_report("a drive without locks, and a run that needs one", wrong_count, first->earlier_text, first->name);
}

/**
 * Be the other program: start the run, add a part, tell the tests, and wait for the end.
 *
 * @param int descriptor
 *   Where a byte tells the tests that the file is open.
 */
static void hold_file(int descriptor) {
  static const char *const cells[] = {"a"};
  struct checkpoint *checkpoint = checkpoint_create(&short_run, NULL);
  enum checkpoint_status add_status = checkpoint_add(checkpoint, 1, cells, 1, NULL);
  ssize_t written_length = (add_status == CHECKPOINT_OK) ? write(descriptor, "x", 1) : 0;

  // It must never return to the tests. Without the byte, they notice its end.
  pid_t itself = getpid();
  if (written_length != 1) {
    (void)kill(itself, SIGKILL);
  }

  // pause() comes back after a signal that is handled, and always with -1.
  int pause_status = -1;
  while (pause_status == -1) {
    pause_status = pause();
  }
}

/**
 * Start the other program, and wait until it has the file.
 *
 * @return pid_t
 *   Its number, which kill_other_program() needs; -1 when it can't be started.
 */
static pid_t start_other_program(void) {
  int descriptors[2] = {-1, -1};
  int pipe_status = pipe(descriptors);
  if (pipe_status != 0) {
    return -1;
  }
  (void)fflush(NULL); // Otherwise both programs would print what still waits.
  pid_t child = fork();
  if (child == 0) {
    hold_file(descriptors[1]);
  }
  (void)close(descriptors[1]); // Only the child has this end, so its death ends the pipe.
  char byte = '\0';
  ssize_t read_length = read(descriptors[0], &byte, 1);
  if (read_length != 1) {
    printf("The other program doesn't have the file.\n");
  }
  (void)close(descriptors[0]); // It was only read.
  return child;
}

/**
 * Kill the other program, and wait for its end.
 *
 * @param pid_t child
 *   Its number.
 *
 * @return size_t
 *   0 on success; otherwise 1.
 */
static size_t kill_other_program(pid_t child) {
  if (child < 0) {
    return 1;
  }
  int status = 0;
  int kill_status = kill(child, SIGKILL);
  pid_t ended = waitpid(child, &status, 0);
  return (kill_status == 0 && ended == child) ? 0 : 1;
}

/**
 * Check that a file is refused while another program has it, and not any more when that one
 * is killed.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_other_program(void) {
  size_t wrong_count = write_files(NULL, NULL);
  pid_t child = start_other_program();
  wrong_count += refuse_all();
  size_t failure_count = checked_files_report("three functions", wrong_count, STOPPED_TEXT, "another program has the file");
  wrong_count = kill_other_program(child);
  struct checkpoint *checkpoint = test_run_resume_short(NULL);
  wrong_count += (checkpoint == NULL);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return failure_count + checked_files_report("checkpoint_resume()", wrong_count, STOPPED_TEXT, "the other program was killed");
}

/**
 * Start new runs while another program writes the first lines of its file. They don't touch it.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_unfinished_file_in_use(void) {
  size_t wrong_count = write_files(OTHER_TEXT, STOPPED_TEXT);
  FILE *stream = fopen(TEST_NEW_PATH, "r+b");
  if (stream == NULL) {
    return unit_test_report("fopen()", "the file of the other program", false);
  }
  int descriptor = fileno(stream);
  wrong_count += (flock(descriptor, LOCK_EX | LOCK_NB) != 0);
  wrong_count += refuse_run(checkpoint_create, &in_use);
  wrong_count += refuse_run(checkpoint_overwrite, &in_use);
  wrong_count += !checked_files_hold(TEST_PATH, STOPPED_TEXT);

  // Under the run's own name, it can be compared.
  wrong_count += (rename(TEST_NEW_PATH, TEST_PATH) != 0);
  wrong_count += (fclose(stream) != 0);
  return checked_files_report("two functions", wrong_count, OTHER_TEXT, "another program writes its first lines");
}

/**
 * Start a new run where a stop has left an unfinished file, which is longer than the new one.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_unfinished_file_of_a_stop(void) {
  size_t wrong_count = write_files(OTHER_TEXT, NULL);
  struct checkpoint *checkpoint = checkpoint_create(&short_run, NULL);
  wrong_count += (checkpoint == NULL);
  size_t failure_count = checked_files_report("checkpoint_create()", wrong_count, SHORT_LINE, "a stop has left longer first lines");
  enum checkpoint_status close_status = checkpoint_close(&checkpoint, NULL);
  return failure_count + unit_test_report("checkpoint_close()", "the file that took the place of longer first lines", close_status == CHECKPOINT_OK);
}

/**
 * End the run of the other program: its file is deleted.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t end_run(void) {
  return unlink(TEST_PATH) != 0;
}

/**
 * Start a new run in the other program: its file takes the place of the run's. An error of an
 * earlier call is left behind, which has nothing to do with it.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t start_run(void) {
  size_t wrong_count = (unlink(TEST_PATH) != 0); // The library has it open, so the next one is another file.
  wrong_count += checked_files_write(OTHER_TEXT);
  errno = EIO;
  return wrong_count;
}

/**
 * Put a link to a file on another drive in the place of the run's. It reads as an empty
 * file.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t link_other_drive(void) {
  size_t wrong_count = (unlink(TEST_PATH) != 0);
  return wrong_count + (symlink("/dev/null", TEST_PATH) != 0);
}

/**
 * Add a part in the other program, which ends without the rest.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t add_late_part(void) {
  FILE *stream = fopen(TEST_PATH, "ab");
  if (stream == NULL) {
    return 1;
  }
  int write_status = fputs("2,late\n", stream);
  int close_status = fclose(stream);
  return write_status < 0 || close_status != 0;
}

/**
 * Check a part that another program adds just before the lock: the file is read after it,
 * so the part isn't lost.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_late_part(void) {
  static const char *const cells[] = {"b"};
  size_t wrong_count = write_files(NULL, STOPPED_TEXT);
  planned_calls_start((struct call_plan){.lock_program = add_late_part});
  struct checkpoint *checkpoint = test_run_resume_short(NULL);
  struct call_report report = planned_calls_stop();
  wrong_count += (report.lock_count == 0);
  wrong_count += report.wrong_count;
  wrong_count += (checkpoint_add(checkpoint, 0, cells, 1, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("checkpoint_resume()", wrong_count, STOPPED_TEXT "2,late\n0,b\n", "another program adds a part just before the lock");
}

/**
 * A start that comes a moment too late, or that the system refuses.
 */
struct lock_case {

  /**
   * The name of the check.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * How the run is opened. There is a file of an earlier one.
   *
   * @var open_run_function open_run.
   */
  open_run_function open_run;

  /**
   * What happens meanwhile.
   *
   * @var struct call_plan plan.
   */
  struct call_plan plan;

  /**
   * The refusal.
   *
   * @var const struct expected_error *expected.
   */
  const struct expected_error *expected;

  /**
   * What the file has afterwards; NULL when there is none.
   *
   * @var const char *expected_text.
   */
  const char *expected_text;
};

/**
 * Open a run while something happens before the file is opened and locked, or while a call
 * fails.
 *
 * @param const struct lock_case *late
 *   What happens.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_late_lock(const struct lock_case *late) {
  size_t wrong_count = write_files(NULL, STOPPED_TEXT);
  planned_calls_start(late->plan);
  wrong_count += refuse_run(late->open_run, late->expected);
  struct call_report report = planned_calls_stop();
  wrong_count += (report.lock_count != 1);
  wrong_count += report.wrong_count;
  wrong_count += (report.unlocked_count != 0);
  return checked_files_report("a lock that comes too late", wrong_count, late->expected_text, late->name);
}

/**
 * Check each start that comes too late, or that the system refuses.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_late_locks(void) {
  static const struct expected_error missing = {CHECKPOINT_MISSING, CHECKPOINT_STEP_OPEN, 0, ENOENT, "cannot open '" TEST_PATH "': No such file or directory."};
  static const struct expected_error device = {CHECKPOINT_READ_FAILED, CHECKPOINT_STEP_OPEN, 0, EINVAL, "cannot open '" TEST_PATH "': The path leads to something else than a file."};
  static const struct expected_error lock_error = {CHECKPOINT_READ_FAILED, CHECKPOINT_STEP_OPEN, 0, EIO, "cannot open '" TEST_PATH "': Input/output error."};
  static const struct expected_error write_error = {CHECKPOINT_WRITE_FAILED, CHECKPOINT_STEP_WRITE, 0, EIO, "cannot write '" TEST_PATH "': Input/output error."};
  static const struct lock_case cases[] = {
    {"to go on: the other run ends", resume_run, {.lock_program = end_run}, &missing, NULL},
    {"to go on: another run begins", resume_run, {.lock_program = start_run, .lock_status = FILE_REPLACED}, &taken_away, OTHER_TEXT},
    {"to go on: the path leads to a device", resume_run, {.lock_program = link_other_drive}, &device, ""},
    {"a new run: another one begins", checkpoint_overwrite, {.lock_program = start_run, .lock_status = FILE_REPLACED}, &taken_away, OTHER_TEXT},
    {"a new run: only the earlier file gets no lock", checkpoint_overwrite, {.lock_status = FILE_NO_LOCKS, .lock_error = ENOLCK}, &no_locks, STOPPED_TEXT},
    {"to go on: the lock fails", resume_run, {.lock_status = FILE_WRITE_FAILED, .lock_error = EIO}, &lock_error, STOPPED_TEXT},
    {"a new run: the lock fails", checkpoint_overwrite, {.lock_status = FILE_WRITE_FAILED, .lock_error = EIO}, &lock_error, STOPPED_TEXT},
    {"a new run: it doesn't get its name", checkpoint_overwrite, {.name_error = EIO}, &write_error, STOPPED_TEXT},
  };
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    failure_count += check_late_lock(&cases[i]);
  }
  return failure_count;
}

/**
 * Start a new run while the earlier one ends and deletes its file. There is nothing in the way any
 * more, so the run begins.
 *
 * @param open_run_function open_run
 *   How the run is opened: checkpoint_create() or checkpoint_overwrite().
 * @param const char *name
 *   The name of the check.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_earlier_run_that_ends(open_run_function open_run, const char *name) {
  size_t wrong_count = write_files(NULL, STOPPED_TEXT);
  planned_calls_start((struct call_plan){.lock_program = end_run});
  struct checkpoint_error error = test_errors_spoil();
  struct checkpoint *checkpoint = open_run(&short_run, &error);
  struct call_report report = planned_calls_stop();
  wrong_count += report.lock_count != 1 || report.wrong_count != 0;
  wrong_count += checkpoint == NULL || !test_errors_is_clear(&error);
  size_t failure_count = checked_files_report("the earlier run ends meanwhile", wrong_count, SHORT_LINE, name);
  enum checkpoint_status close_status = checkpoint_close(&checkpoint, NULL);
  return failure_count + (close_status != CHECKPOINT_OK);
}

/**
 * Start a new run while the system can't write the folder to the disk. The file has its name then,
 * and an earlier one is gone, so the run begins and goes its way.
 *
 * @param open_run_function open_run
 *   How the run is opened: checkpoint_create() or checkpoint_overwrite().
 * @param const char *earlier_text
 *   What the file of an earlier run holds; NULL when there is none.
 * @param const char *name
 *   The name of the check.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_folder_error(open_run_function open_run, const char *earlier_text, const char *name) {
  size_t wrong_count = write_files(NULL, earlier_text);
  planned_calls_start((struct call_plan){.folder_error = EIO});
  struct checkpoint_error error = test_errors_spoil();
  struct checkpoint *checkpoint = open_run(&short_run, &error);
  struct call_report report = planned_calls_stop();
  wrong_count += report.wrong_count != 0 || report.unlocked_count != 0;
  wrong_count += checkpoint == NULL || !test_errors_is_clear(&error);
  wrong_count += (checkpoint_add(checkpoint, 0, first_cells, 1, NULL) != CHECKPOINT_OK);
  wrong_count += (checkpoint_close(&checkpoint, NULL) != CHECKPOINT_OK);
  return checked_files_report("a folder that can't be written to the disk", wrong_count, SHORT_LINE "0,b\n", name);
}

/**
 * Put a link that leads to itself in the place of the run's file. The system can't say then which
 * file is there.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t link_to_itself(void) {
  size_t wrong_count = (unlink(TEST_PATH) != 0);
  return wrong_count + (symlink(TEST_PATH, TEST_PATH) != 0);
}

/**
 * Open a run while the system can't say which file is at its path. The error has the reason of the
 * system, and doesn't say that somebody has taken the file away.
 *
 * @param open_run_function open_run
 *   How the run is opened. There is a file of an earlier one.
 * @param const char *name
 *   The name of the check.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_unknown_place(open_run_function open_run, const char *name) {
  static const struct expected_error endless_link = {CHECKPOINT_READ_FAILED, CHECKPOINT_STEP_OPEN, 0, ELOOP, "cannot open '" TEST_PATH "': Too many levels of symbolic links."};
  size_t wrong_count = write_files(NULL, STOPPED_TEXT);
  planned_calls_start((struct call_plan){.lock_program = link_to_itself});
  wrong_count += refuse_run(open_run, &endless_link);
  struct call_report report = planned_calls_stop();
  wrong_count += (report.lock_count != 1);
  wrong_count += report.wrong_count;

  // The link is still there. Without it, nothing is.
  wrong_count += (unlink(TEST_PATH) != 0);
  return checked_files_report("the system can't say which file is there", wrong_count, NULL, name);
}

/** {@inheritdoc} */
size_t run_lock_unit_tests(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(first_starts) / sizeof(first_starts[0]); i++) {
    failure_count += check_second_start(&first_starts[i], CHECKPOINT_LOCK_NEEDED, "the second start");
    failure_count += check_second_start(&first_starts[i], CHECKPOINT_LOCK_OPTIONAL, "the second start of a run that goes without a lock where it has to");
    failure_count += check_drive_without_locks(&first_starts[i]);
    failure_count += check_needed_lock(&first_starts[i]);
  }
  failure_count += check_other_program();
  failure_count += check_unfinished_file_in_use();
  failure_count += check_unfinished_file_of_a_stop();
  failure_count += check_late_locks();
  failure_count += check_folder_error(checkpoint_create, NULL, "a new run begins");
  failure_count += check_folder_error(checkpoint_overwrite, STOPPED_TEXT, "a new run begins in the place of an earlier one");
  failure_count += check_earlier_run_that_ends(checkpoint_create, "a new run");
  failure_count += check_earlier_run_that_ends(checkpoint_overwrite, "a new run that would replace it");
  failure_count += check_unknown_place(resume_run, "a run that goes on");
  failure_count += check_unknown_place(checkpoint_overwrite, "a new run in the place of an earlier one");
  failure_count += check_late_part();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
