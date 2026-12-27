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
#include <filehelper.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "kept_messages.h"
#include "lock_unit_tests.h"
#include "planned_calls.h"
#include "test_files.h"

/**
 * The first line of the run's file, the file of a run that was stopped, and that of another
 * program. The last one is the longest.
 */
#define FIRST_LINE "seed: 7\n"
#define STOPPED_TEXT FIRST_LINE "1,a\n"
#define OTHER_TEXT FIRST_LINE "0,other\n2,other\n"

/**
 * How many parts the run has.
 */
#define PART_COUNT 3

/**
 * What every message of the library begins with: its level and the source.
 */
#define MESSAGE_START "ERROR checkpoint: "

/**
 * The message about a file that another program has.
 */
#define IN_USE_MESSAGE MESSAGE_START "'" TEST_PATH "' is in use by another program.\n"

/**
 * What the run depends on.
 */
static const struct checkpoint_value test_values[] = {{"seed", "7"}};

/**
 * The tests' run.
 */
static const struct checkpoint_run test_run = {.path = TEST_PATH, .values = test_values, .value_count = 1, .part_count = PART_COUNT, .max_cell_count = 1};

/**
 * Take a part: a checkpoint_taker.
 *
 * @param size_t part
 *   Not used.
 * @param const char *const *cells
 *   Not used.
 * @param size_t cell_count
 *   Not used.
 * @param void *context
 *   Not used.
 *
 * @return int
 *   0.
 */
static int take_part(size_t part, const char *const *cells, size_t cell_count, void *context) {
  (void)part;
  (void)cells;
  (void)cell_count;
  (void)context;
  return 0;
}

/**
 * Opens the tests' run in one of the three ways.
 *
 * @return struct checkpoint*
 *   The open file, which the caller closes; NULL when it was refused.
 */
typedef struct checkpoint *(*run_opener)(void);

/**
 * Start the tests' run as a new one.
 *
 * @return struct checkpoint*
 *   The open file; NULL when it was refused.
 */
static struct checkpoint *create_run(void) {
  return checkpoint_create(&test_run);
}

/**
 * Start the tests' run in the place of an earlier one.
 *
 * @return struct checkpoint*
 *   The open file; NULL when it was refused.
 */
static struct checkpoint *overwrite_run(void) {
  return checkpoint_overwrite(&test_run);
}

/**
 * Go on with the tests' run.
 *
 * @return struct checkpoint*
 *   The open file; NULL when it was refused.
 */
static struct checkpoint *resume_run(void) {
  return checkpoint_resume(&test_run, take_part, NULL);
}

/**
 * Try to start a run whose file is in use, to replace the file, and to go on with it.
 *
 * @return int
 *   How many things were wrong.
 */
static int refuse_all(void) {
  int wrong_count = kept_messages_start();
  wrong_count += create_run() != NULL;
  wrong_count += overwrite_run() != NULL;
  wrong_count += resume_run() != NULL;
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
  int wrong_count = test_files_prepare();
  if (new_text != NULL) {
    wrong_count += test_files_write(new_text);
    wrong_count += rename(TEST_PATH, TEST_NEW_PATH) != 0;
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
   * @var run_opener open_run.
   */
  run_opener open_run;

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
  for (size_t part = 0; part < PART_COUNT; part++) {
    if (!checkpoint_has_part(checkpoint, part)) {
      wrong_count += checkpoint_add(checkpoint, part, cells, 1);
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
 *   The number of failures.
 */
static int check_second_start(const struct first_start *first) {
  static const char *const cells[] = {"b"};
  int wrong_count = write_files(NULL, first->earlier_text);
  planned_calls_start((struct call_plan){.lock_number = 0});
  struct checkpoint *checkpoint = first->open_run();
  wrong_count += refuse_all();
  wrong_count += !test_files_are(first->text);
  wrong_count += checkpoint_add(checkpoint, 0, cells, 1);
  wrong_count += checkpoint_close(checkpoint);

  struct checkpoint *next_checkpoint = resume_run();
  wrong_count += next_checkpoint == NULL;
  wrong_count += !test_files_are(first->later_text);
  wrong_count += complete_run(next_checkpoint);
  struct call_report report = planned_calls_stop();
  wrong_count += report.unlocked_count != 0;
  return test_files_report("the second start", wrong_count, NULL, first->name);
}

/**
 * Start a run a second time, whichever way the first one has begun.
 *
 * @return int
 *   The number of failures.
 */
static int check_second_starts(void) {
  static const struct first_start starts[] = {
    {"a run that goes on", resume_run, STOPPED_TEXT, STOPPED_TEXT, STOPPED_TEXT "0,b\n"},
    {"a new run", create_run, NULL, FIRST_LINE, FIRST_LINE "0,b\n"},
    {"a new run in the place of an earlier one", overwrite_run, STOPPED_TEXT, FIRST_LINE, FIRST_LINE "0,b\n"},
  };
  int failures = 0;
  for (size_t i = 0; i < sizeof(starts) / sizeof(starts[0]); i++) {
    failures += check_second_start(&starts[i]);
  }
  return failures;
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
  int add_status = checkpoint_add(checkpoint, 1, cells, 1);
  ssize_t written_length = (add_status == 0) ? write(descriptor, "x", 1) : 0;

  // It must never return to the tests. Without the byte, they notice its end.
  pid_t itself = getpid();
  if (written_length != 1) {
    (void)kill(itself, SIGKILL);
  }
  for (;;) {
    (void)pause();
  }
}

/**
 * Check that a file is refused while another program has it, and not any more when that one
 * is killed.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_other_program(void) {
  int descriptors[2] = {-1, -1};
  int wrong_count = write_files(NULL, NULL);
  int pipe_status = pipe(descriptors);
  if (pipe_status != 0) {
    return unit_test_report("pipe()", 0, "the pipe of the test");
  }
  (void)fflush(NULL); // Otherwise both programs would print what still waits.
  pid_t child = fork();
  if (child == 0) {
    hold_file(descriptors[1]);
  }
  (void)close(descriptors[1]); // Only the child has this end, so its death ends the pipe.
  char byte = '\0';
  wrong_count += child < 0;
  wrong_count += read(descriptors[0], &byte, 1) != 1;
  (void)close(descriptors[0]); // It was only read.
  wrong_count += refuse_all();
  int failures = test_files_report("three functions", wrong_count, STOPPED_TEXT, "another program has the file");
  if (child > 0) {
    int status = 0;
    wrong_count = kill(child, SIGKILL) != 0;
    wrong_count += waitpid(child, &status, 0) != child;
  }
  struct checkpoint *checkpoint = resume_run();
  wrong_count += checkpoint == NULL;
  wrong_count += checkpoint_close(checkpoint);
  return failures + test_files_report("checkpoint_resume()", wrong_count, STOPPED_TEXT, "the other program was killed");
}

/**
 * Check the file that isn't complete yet: a new run doesn't touch that of another program,
 * and takes over the one that a stop has left, although it is longer.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_incomplete_file(void) {
  int wrong_count = write_files(OTHER_TEXT, STOPPED_TEXT);
  FILE *stream = fopen(TEST_NEW_PATH, "r+b");
  if (stream == NULL) {
    return unit_test_report("fopen()", 0, "the file of the other program");
  }
  wrong_count += planned_calls_lock_for_other(stream);
  wrong_count += kept_messages_start();
  wrong_count += create_run() != NULL;
  wrong_count += overwrite_run() != NULL;
  wrong_count += !kept_messages_are(IN_USE_MESSAGE IN_USE_MESSAGE);
  // Under the run's own name, it can be compared.
  wrong_count += rename(TEST_NEW_PATH, TEST_PATH) != 0;
  wrong_count += fclose(stream) != 0;
  int failures = test_files_report("two functions", wrong_count, OTHER_TEXT, "another program writes its first lines");

  wrong_count = write_files(OTHER_TEXT, NULL);
  struct checkpoint *checkpoint = create_run();
  wrong_count += checkpoint == NULL;
  failures += test_files_report("checkpoint_create()", wrong_count, FIRST_LINE, "a stop has left longer first lines");
  int close_status = checkpoint_close(checkpoint);
  return failures + unit_test_report("checkpoint_close()", close_status == 0, "the file of the last check");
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
 * Start a new run in the other program: its file takes the place of the run's.
 *
 * @return int
 *   How many things were wrong.
 */
static int start_run(void) {
  int wrong_count = (unlink(TEST_PATH) != 0); // The library has it open, so the next one is another file.
  return wrong_count + test_files_write(OTHER_TEXT);
}

/**
 * Put a link to a file on another drive in the place of the run's. It reads as an empty
 * file.
 *
 * @return int
 *   How many things were wrong.
 */
static int link_other_drive(void) {
  int wrong_count = unlink(TEST_PATH) != 0;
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
  struct checkpoint *checkpoint = resume_run();
  struct call_report report = planned_calls_stop();
  wrong_count += report.lock_count == 0;
  wrong_count += report.wrong_count;
  wrong_count += checkpoint_add(checkpoint, 0, cells, 1);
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
   * @var run_opener open_run.
   */
  run_opener open_run;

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
 * Let something happen between the opening of the file and its lock, or let a call fail.
 *
 * @return int
 *   The number of failures.
 */
static int check_late_locks(void) {
  static const char lock_error[] = MESSAGE_START "cannot lock '" TEST_PATH "': Input/output error.\n";
  static const char write_error[] = MESSAGE_START "cannot write '" TEST_PATH "': Input/output error.\n";
  static const struct lock_case cases[] = {
    {"to go on: the other run ends", resume_run, {.lock_number = 1, .program = end_run}, IN_USE_MESSAGE, NULL},
    {"to go on: another run begins", resume_run, {.lock_number = 1, .program = start_run}, IN_USE_MESSAGE, OTHER_TEXT},
    {"to go on: the path leads to another drive", resume_run, {.lock_number = 1, .program = link_other_drive}, IN_USE_MESSAGE, ""},
    {"a new run: the earlier one ends", overwrite_run, {.lock_number = 1, .program = end_run}, IN_USE_MESSAGE, NULL},
    {"a new run: another one begins", overwrite_run, {.lock_number = 1, .program = start_run}, IN_USE_MESSAGE, OTHER_TEXT},
    {"to go on: the lock fails", resume_run, {.lock_number = 1, .lock_error = EIO}, lock_error, STOPPED_TEXT},
    {"a new run: the lock fails", overwrite_run, {.lock_number = 1, .lock_error = EIO}, lock_error, STOPPED_TEXT},
    {"a new run: it doesn't get its name", overwrite_run, {.name_error = EIO}, write_error, STOPPED_TEXT},
  };
  int failures = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    int wrong_count = write_files(NULL, STOPPED_TEXT);
    planned_calls_start(cases[i].plan);
    wrong_count += kept_messages_start();
    wrong_count += cases[i].open_run() != NULL;
    wrong_count += !kept_messages_are(cases[i].message);
    struct call_report report = planned_calls_stop();
    wrong_count += report.lock_count != 1;
    wrong_count += report.wrong_count;
    wrong_count += report.unlocked_count != 0;
    failures += test_files_report("a lock that comes too late", wrong_count, cases[i].expected_text, cases[i].name);
  }
  return failures;
}

/** {@inheritdoc} */
int run_lock_unit_tests(void) {
  int failures = check_second_starts();
  failures += check_other_program();
  failures += check_incomplete_file();
  failures += check_late_locks();
  failures += check_late_part();
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
