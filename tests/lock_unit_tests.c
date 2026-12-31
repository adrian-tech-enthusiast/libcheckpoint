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
 * For fork(), kill(), pause(), pipe(), symlink(), unlink() and waitpid(), which C11 doesn't
 * have.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "kept_messages.h"
#include "lock_unit_tests.h"
#include "planned_calls.h"
#include "test_files.h"
#include "test_run.h"

/**
 * The file of a run that was stopped, and that of another program, which is longer.
 */
#define STOPPED_TEXT SHORT_LINE "1,a\n"
#define OTHER_TEXT SHORT_LINE "0,other\n2,other\n"

/**
 * The messages about a file that somebody has already, and about one that has gone meanwhile.
 */
#define IN_USE_MESSAGE MESSAGE_START "'" TEST_PATH "' is in use by this program or another one.\n"
#define TAKEN_AWAY_MESSAGE MESSAGE_START "'" TEST_PATH "' was taken away while it was opened. Try again.\n"

/**
 * The warning for a drive without locks.
 */
#define NO_LOCK_MESSAGE "WARNING checkpoint: '" TEST_PATH "' has no lock, because its drive gives none. Another program that uses it isn't noticed.\n"

/**
 * The warning for a lock that fails for another reason.
 */
#define FAILED_LOCK_MESSAGE "WARNING checkpoint: cannot lock '" TEST_PATH "': Input/output error. The run goes on, and another program that uses the file isn't noticed.\n"

/**
 * Opens the tests' run in one of the three ways.
 *
 * @return struct checkpoint*
 *   The open file, which the caller closes; NULL when it was refused.
 */
typedef struct checkpoint* (*open_run_function)(void);

/**
 * Start the tests' run as a new one.
 *
 * @return struct checkpoint*
 *   The open file; NULL when it was refused.
 */
static struct checkpoint* create_run(void) {
  return checkpoint_create(&short_run);
}

/**
 * Start the tests' run in the place of an earlier one.
 *
 * @return struct checkpoint*
 *   The open file; NULL when it was refused.
 */
static struct checkpoint* overwrite_run(void) {
  return checkpoint_overwrite(&short_run);
}

/**
 * Try to start a run whose file is in use, to replace the file, and to go on with it.
 *
 * @return int
 *   How many things were wrong.
 */
static int refuse_all(void) {
  int wrong_count = kept_messages_start();
  wrong_count += (create_run() != NULL);
  wrong_count += (overwrite_run() != NULL);
  wrong_count += (test_run_resume_short() != NULL);
  wrong_count += !kept_messages_are(IN_USE_MESSAGE IN_USE_MESSAGE IN_USE_MESSAGE);
  return wrong_count;
}

/**
 * Write a file with the name that a new one has at first, and the run's own file.
 *
 * @param const char *new_text
 *   What the first one holds; NULL for no such file.
 * @param const char *text
 *   What the run's file holds; NULL for no such file.
 *
 * @return int
 *   How many things were wrong.
 */
static int write_files(const char *new_text, const char *text) {
  int wrong_count = 0;
  test_files_clear();
  if (new_text != NULL) {
    wrong_count += test_files_write(new_text);
    wrong_count += (rename(TEST_PATH, TEST_NEW_PATH) != 0);
  }
  if (text != NULL) {
    wrong_count += test_files_write(text);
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

  /**
   * How often the start asks for a lock: once for each file that it has.
   *
   * @var size_t lock_count.
   */
  size_t lock_count;
};

/**
 * The three ways.
 */
static const struct first_start first_starts[] = {
  {"a run that goes on", test_run_resume_short, STOPPED_TEXT, STOPPED_TEXT, STOPPED_TEXT "0,b\n", 1},
  {"a new run", create_run, NULL, SHORT_LINE, SHORT_LINE "0,b\n", 1},
  {"a new run in the place of an earlier one", overwrite_run, STOPPED_TEXT, SHORT_LINE, SHORT_LINE "0,b\n", 2},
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
 * @return int
 *   The number of things that were wrong.
 */
static int complete_run(struct checkpoint *checkpoint) {
  static const char *const cells[] = {"c"};
  int wrong_count = 0;
  for (size_t part = 0; part < SHORT_PART_COUNT; part++) {
    if (!checkpoint_has_part(checkpoint, part)) {
      wrong_count += (checkpoint_add(checkpoint, part, cells, 1) != CHECKPOINT_PART_WRITTEN);
    }
  }
  return wrong_count + checkpoint_finish(checkpoint);
}

/**
 * Start the run a second time while its file is open. The lock ends with the close, and the end
 * of the run deletes the file under a lock.
 *
 * @param const struct first_start *first
 *   How the file was opened the first time.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_second_start(const struct first_start *first) {
  int wrong_count = write_files(NULL, first->earlier_text);
  planned_calls_start((struct call_plan){.lock_number = 0});
  struct checkpoint *checkpoint = first->open_run();
  wrong_count += refuse_all();
  wrong_count += !test_files_are(first->text);
  wrong_count += (checkpoint_add(checkpoint, 0, first_cells, 1) != CHECKPOINT_PART_WRITTEN);
  wrong_count += checkpoint_close(checkpoint);

  struct checkpoint *next_checkpoint = test_run_resume_short();
  wrong_count += (next_checkpoint == NULL);
  wrong_count += !test_files_are(first->later_text);
  wrong_count += complete_run(next_checkpoint);
  struct call_report report = planned_calls_stop();
  wrong_count += (report.unlocked_count != 0);
  return test_files_report("the second start", wrong_count, NULL, first->name);
}

/**
 * Start a run whose file gets no lock. It works, warns once, and asks for no lock twice.
 *
 * @param const struct first_start *first
 *   How the file is opened.
 * @param struct call_plan plan
 *   Which lock fails, and why.
 * @param const char *message
 *   The warning.
 * @param const char *subject
 *   What the check is about.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_start_without_lock(const struct first_start *first, struct call_plan plan, const char *message, const char *subject) {
  int wrong_count = write_files(NULL, first->earlier_text);
  planned_calls_start(plan);
  wrong_count += kept_messages_start();
  struct checkpoint *checkpoint = first->open_run();
  wrong_count += (checkpoint_add(checkpoint, 0, first_cells, 1) != CHECKPOINT_PART_WRITTEN);
  wrong_count += checkpoint_close(checkpoint);
  wrong_count += !kept_messages_are(message);
  struct call_report report = planned_calls_stop();
  wrong_count += (report.lock_count != first->lock_count);
  return test_files_report(subject, wrong_count, first->later_text, first->name);
}

/**
 * Start a run on a drive that has no locks.
 *
 * @param const struct first_start *first
 *   How the file is opened.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_drive_without_locks(const struct first_start *first) {
  const struct call_plan plan = {.lock_number = 1, .lock_error = ENOLCK};
  return check_start_without_lock(first, plan, NO_LOCK_MESSAGE, "a drive without locks");
}

/**
 * Start a new run whose file has its name, and then its lock fails. The warning has the reason of
 * the system, and doesn't blame the drive.
 *
 * @param const struct first_start *first
 *   How the file is opened. It isn't a run that goes on: that one is refused then.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_last_lock(const struct first_start *first) {
  const struct call_plan plan = {.lock_number = first->lock_count, .lock_error = EIO};
  return check_start_without_lock(first, plan, FAILED_LOCK_MESSAGE, "a lock that fails behind the name");
}

/**
 * Be the other program: start the run, add a part, tell the tests, and wait for the end.
 *
 * @param int descriptor
 *   Where a byte tells the tests that the file is open.
 */
static void hold_file(int descriptor) {
  static const char *const cells[] = {"a"};
  struct checkpoint *checkpoint = create_run();
  int add_status = (checkpoint_add(checkpoint, 1, cells, 1) != CHECKPOINT_PART_WRITTEN);
  ssize_t written_length = (add_status == 0) ? write(descriptor, "x", 1) : 0;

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
 * @return int
 *   0 on success; otherwise 1.
 */
static int kill_other_program(pid_t child) {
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
 * @return int
 *   The number of failed checks.
 */
static int check_other_program(void) {
  int wrong_count = write_files(NULL, NULL);
  pid_t child = start_other_program();
  wrong_count += refuse_all();
  int failure_count = test_files_report("three functions", wrong_count, STOPPED_TEXT, "another program has the file");
  wrong_count = kill_other_program(child);
  struct checkpoint *checkpoint = test_run_resume_short();
  wrong_count += (checkpoint == NULL);
  wrong_count += checkpoint_close(checkpoint);
  return failure_count + test_files_report("checkpoint_resume()", wrong_count, STOPPED_TEXT, "the other program was killed");
}

/**
 * Start new runs while another program writes the first lines of its file. They don't touch it.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_unfinished_file_in_use(void) {
  int wrong_count = write_files(OTHER_TEXT, STOPPED_TEXT);
  FILE *stream = fopen(TEST_NEW_PATH, "r+b");
  if (stream == NULL) {
    return unit_test_report("fopen()", 0, "the file of the other program");
  }
  wrong_count += planned_calls_lock_for_other(stream);
  wrong_count += kept_messages_start();
  wrong_count += (create_run() != NULL);
  wrong_count += (overwrite_run() != NULL);
  wrong_count += !kept_messages_are(IN_USE_MESSAGE IN_USE_MESSAGE);
  wrong_count += !test_files_hold(TEST_PATH, STOPPED_TEXT);

  // Under the run's own name, it can be compared.
  wrong_count += (rename(TEST_NEW_PATH, TEST_PATH) != 0);
  wrong_count += (fclose(stream) != 0);
  return test_files_report("two functions", wrong_count, OTHER_TEXT, "another program writes its first lines");
}

/**
 * Start a new run where a stop has left an unfinished file, which is longer than the new one.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_unfinished_file_of_a_stop(void) {
  int wrong_count = write_files(OTHER_TEXT, NULL);
  struct checkpoint *checkpoint = create_run();
  wrong_count += (checkpoint == NULL);
  int failure_count = test_files_report("checkpoint_create()", wrong_count, SHORT_LINE, "a stop has left longer first lines");
  int close_status = checkpoint_close(checkpoint);
  return failure_count + unit_test_report("checkpoint_close()", close_status == 0, "the file that took the place of longer first lines");
}

/**
 * End the run of the other program: its file is deleted.
 *
 * @return int
 *   How many things were wrong.
 */
static int end_run(void) {
  return unlink(TEST_PATH) != 0;
}

/**
 * Start a new run in the other program: its file takes the place of the run's. An error of an
 * earlier call is left behind, which has nothing to do with it.
 *
 * @return int
 *   How many things were wrong.
 */
static int start_run(void) {
  int wrong_count = (unlink(TEST_PATH) != 0); // The library has it open, so the next one is another file.
  wrong_count += test_files_write(OTHER_TEXT);
  errno = EIO;
  return wrong_count;
}

/**
 * Put a link to a file on another drive in the place of the run's. It reads as an empty
 * file.
 *
 * @return int
 *   How many things were wrong.
 */
static int link_other_drive(void) {
  int wrong_count = (unlink(TEST_PATH) != 0);
  return wrong_count + (symlink("/dev/null", TEST_PATH) != 0);
}

/**
 * Add a part in the other program, which ends without the rest.
 *
 * @return int
 *   How many things were wrong.
 */
static int add_late_part(void) {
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
 * @return int
 *   The number of failed checks.
 */
static int check_late_part(void) {
  static const char *const cells[] = {"b"};
  int wrong_count = write_files(NULL, STOPPED_TEXT);
  planned_calls_start((struct call_plan){.lock_number = 1, .program = add_late_part});
  struct checkpoint *checkpoint = test_run_resume_short();
  struct call_report report = planned_calls_stop();
  wrong_count += (report.lock_count == 0);
  wrong_count += report.wrong_count;
  wrong_count += (checkpoint_add(checkpoint, 0, cells, 1) != CHECKPOINT_PART_WRITTEN);
  wrong_count += checkpoint_close(checkpoint);
  return test_files_report("checkpoint_resume()", wrong_count, STOPPED_TEXT "2,late\n0,b\n", "another program adds a part just before the lock");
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
   * The message.
   *
   * @var const char *message.
   */
  const char *message;

  /**
   * What the file has afterwards; NULL when there is none.
   *
   * @var const char *expected_text.
   */
  const char *expected_text;
};

/**
 * Open a run while something happens between the opening of the file and its lock, or while a
 * call fails.
 *
 * @param const struct lock_case *late
 *   What happens.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_late_lock(const struct lock_case *late) {
  int wrong_count = write_files(NULL, STOPPED_TEXT);
  planned_calls_start(late->plan);
  wrong_count += kept_messages_start();
  wrong_count += (late->open_run() != NULL);
  wrong_count += !kept_messages_are(late->message);
  struct call_report report = planned_calls_stop();
  wrong_count += (report.lock_count != 1);
  wrong_count += report.wrong_count;
  wrong_count += (report.unlocked_count != 0);
  return test_files_report("a lock that comes too late", wrong_count, late->expected_text, late->name);
}

/**
 * Check each start that comes too late, or that the system refuses.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_late_locks(void) {
  static const char lock_error[] = MESSAGE_START "cannot lock '" TEST_PATH "': Input/output error.\n";
  static const char write_error[] = MESSAGE_START "cannot write '" TEST_PATH "': Input/output error.\n";
  static const struct lock_case cases[] = {
    {"to go on: the other run ends", test_run_resume_short, {.lock_number = 1, .program = end_run}, TAKEN_AWAY_MESSAGE, NULL},
    {"to go on: another run begins", test_run_resume_short, {.lock_number = 1, .program = start_run}, TAKEN_AWAY_MESSAGE, OTHER_TEXT},
    {"to go on: the path leads to another drive", test_run_resume_short, {.lock_number = 1, .program = link_other_drive}, TAKEN_AWAY_MESSAGE, ""},
    {"a new run: the earlier one ends", overwrite_run, {.lock_number = 1, .program = end_run}, TAKEN_AWAY_MESSAGE, NULL},
    {"a new run: another one begins", overwrite_run, {.lock_number = 1, .program = start_run}, TAKEN_AWAY_MESSAGE, OTHER_TEXT},
    {"to go on: the lock fails", test_run_resume_short, {.lock_number = 1, .lock_error = EIO}, lock_error, STOPPED_TEXT},
    {"a new run: the lock fails", overwrite_run, {.lock_number = 1, .lock_error = EIO}, lock_error, STOPPED_TEXT},
    {"a new run: it doesn't get its name", overwrite_run, {.name_error = EIO}, write_error, STOPPED_TEXT},
  };
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    failure_count += check_late_lock(&cases[i]);
  }
  return failure_count;
}

/**
 * Put a link that leads to itself in the place of the run's file. The system can't say then which
 * file is there.
 *
 * @return int
 *   How many things were wrong.
 */
static int link_to_itself(void) {
  int wrong_count = (unlink(TEST_PATH) != 0);
  return wrong_count + (symlink(TEST_PATH, TEST_PATH) != 0);
}

/**
 * Open a run while the system can't say which file is at its path. The message has the reason of
 * the system, and doesn't say that somebody has taken the file away.
 *
 * @param open_run_function open_run
 *   How the run is opened. There is a file of an earlier one.
 * @param const char *name
 *   The name of the check.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_unknown_place(open_run_function open_run, const char *name) {
  int wrong_count = write_files(NULL, STOPPED_TEXT);
  planned_calls_start((struct call_plan){.lock_number = 1, .program = link_to_itself});
  wrong_count += kept_messages_start();
  wrong_count += (open_run() != NULL);
  wrong_count += !kept_messages_are(MESSAGE_START "cannot find '" TEST_PATH "': Too many levels of symbolic links.\n");
  struct call_report report = planned_calls_stop();
  wrong_count += (report.lock_count != 1);
  wrong_count += report.wrong_count;

  // The link is still there. Without it, nothing is.
  wrong_count += (unlink(TEST_PATH) != 0);
  return test_files_report("the system can't say which file is there", wrong_count, NULL, name);
}

/** {@inheritdoc} */
int run_lock_unit_tests(void) {
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(first_starts) / sizeof(first_starts[0]); i++) {
    failure_count += check_second_start(&first_starts[i]);
    failure_count += check_drive_without_locks(&first_starts[i]);
    if (first_starts[i].open_run != test_run_resume_short) {
      failure_count += check_last_lock(&first_starts[i]);
    }
  }
  failure_count += check_other_program();
  failure_count += check_unfinished_file_in_use();
  failure_count += check_unfinished_file_of_a_stop();
  failure_count += check_late_locks();
  failure_count += check_unknown_place(test_run_resume_short, "a run that goes on");
  failure_count += check_unknown_place(overwrite_run, "a new run in the place of an earlier one");
  failure_count += check_late_part();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
