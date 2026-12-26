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
 * What every message of the library begins with: the number of LOGGER_ERROR, and the
 * source.
 */
#define MESSAGE_START "3 checkpoint "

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
 * What another program does with the files, just before the library gets a lock.
 *
 * @return int
 *   How many things were wrong.
 */
typedef int (*other_program)(void);

/**
 * A check: runs its checks and returns how many things were wrong.
 */
typedef int (*check_function)(void);

/**
 * Run a check, and count a file that stayed open while it ran.
 *
 * @param check_function check
 *   The check.
 *
 * @return int
 *   How many things were wrong, and 1 more when a file stayed open.
 */
static int run_checked(check_function check) {
  int before_count = test_files_open_descriptor_count();
  int failures = check();
  int after_count = test_files_open_descriptor_count();
  return failures + test_files_file_stayed_open(before_count, after_count);
}

/**
 * What the replaced file_lock() and rename() do. Without a program and an error, they are
 * libfile's and the system's own.
 */
struct call_plan {

  /**
   * Which call of file_lock() this is about, counted from 1; 0 for none.
   *
   * @var size_t call.
   */
  size_t call;

  /**
   * What another program does before the lock; NULL for nothing.
   *
   * @var other_program program.
   */
  other_program program;

  /**
   * The error of the call; 0 for a real lock.
   *
   * @var int error.
   */
  int error;

  /**
   * The error of rename(); 0 for a real one.
   *
   * @var int rename_error.
   */
  int rename_error;

  /**
   * How many calls of file_lock() there were.
   *
   * @var size_t call_count.
   */
  size_t call_count;

  /**
   * How many things were wrong in the other program.
   *
   * @var int wrong_count.
   */
  int wrong_count;
};

/**
 * The plan for the next calls.
 */
static struct call_plan plan;

/**
 * How often a file was deleted, or got another name, while another program could have it.
 */
static int unlocked_count;

/**
 * libfile's own file_lock(), under the name that the linker gives it.
 *
 * @param FILE *stream
 *   The open file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __real_file_lock(FILE *stream);

/**
 * Take the place of file_lock(): it follows the plan.
 *
 * @param FILE *stream
 *   The open file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __wrap_file_lock(FILE *stream);

/**
 * libfile's own file_delete(), under the name that the linker gives it.
 *
 * @param const char *path
 *   The path of the file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __real_file_delete(const char *path);

/**
 * Take the place of file_delete(): it also looks whether the file is locked.
 *
 * @param const char *path
 *   The path of the file.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __wrap_file_delete(const char *path);

/**
 * The system's own rename(), under the name that the linker gives it.
 *
 * @param const char *path
 *   The path of the file.
 * @param const char *later_path
 *   The path that it gets.
 *
 * @return int
 *   0 on success; otherwise -1, with the reason in errno.
 */
int __real_rename(const char *path, const char *later_path);

/**
 * Take the place of rename(): it also looks whether both files are locked.
 *
 * @param const char *path
 *   The path of the file.
 * @param const char *later_path
 *   The path that it gets.
 *
 * @return int
 *   0 on success; otherwise -1, with the reason in errno.
 */
int __wrap_rename(const char *path, const char *later_path);

/** {@inheritdoc} */
int __wrap_file_lock(FILE *stream) {
  plan.call_count++;
  if (plan.call_count == plan.call) {
    if (plan.program != NULL) {
      plan.wrong_count += plan.program();
    }
    if (plan.error != 0) {
      errno = plan.error;
      return 1;
    }
  }
  return __real_file_lock(stream);
}

/**
 * Count a file that another program could have now, because it isn't locked.
 *
 * @param const char *path
 *   The path of the file. It counts only when it is there.
 */
static void count_unlocked_file(const char *path) {
  FILE *stream = fopen(path, "rb");
  if (stream != NULL) {
    int status = __real_file_lock(stream);
    unlocked_count += (status == 0);
    (void)fclose(stream);
  }
}

/** {@inheritdoc} */
int __wrap_file_delete(const char *path) {
  count_unlocked_file(path);
  return __real_file_delete(path);
}

/** {@inheritdoc} */
int __wrap_rename(const char *path, const char *later_path) {
  count_unlocked_file(path);
  count_unlocked_file(later_path);
  if (plan.rename_error != 0) {
    errno = plan.rename_error;
    return -1;
  }
  return __real_rename(path, later_path);
}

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
 * Start the run, or go on with it.
 *
 * @param int is_new
 *   1 for a new run, and 0 for one that goes on.
 *
 * @return struct checkpoint*
 *   The open file; NULL when it is refused.
 */
static struct checkpoint *open_run(int is_new) {
  int is_finished[PART_COUNT];
  return (is_new != 0) ? checkpoint_create(&test_run) : checkpoint_resume(&test_run, take_part, NULL, is_finished);
}

/**
 * Try to start a run whose file is in use, and to go on with it.
 *
 * @return int
 *   How many things were wrong.
 */
static int refuse_both(void) {
  int wrong_count = kept_messages_start();
  wrong_count += (open_run(1) != NULL);
  wrong_count += (open_run(0) != NULL);
  return wrong_count + (kept_messages_are(IN_USE_MESSAGE IN_USE_MESSAGE) == 0);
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
    wrong_count += (__real_rename(TEST_PATH, TEST_NEW_PATH) != 0);
  }
  if (text != NULL) {
    wrong_count += test_files_write(text);
  }
  return wrong_count;
}

/**
 * Check that a file is refused while this program has it open already, and that the first
 * one goes on as if nothing had happened. The file is a new one, one that took the place of
 * an earlier one, and one of a run that goes on.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_second_start(void) {
  static const char *const cells[] = {"b"};
  static const char *const names[] = {"a run that goes on", "a new run", "a new run in the place of an earlier one"};
  int failures = 0;
  for (int i = 0; i < 3; i++) {
    int is_new = (i > 0);
    int wrong_count = write_files(NULL, (i == 1) ? NULL : STOPPED_TEXT);
    const char *text = (is_new != 0) ? FIRST_LINE : STOPPED_TEXT;
    unlocked_count = 0;
    struct checkpoint *checkpoint = open_run(is_new);
    wrong_count += refuse_both();
    wrong_count += (test_files_are(text) == 0);
    wrong_count += checkpoint_add(checkpoint, 0, cells, 1);
    wrong_count += checkpoint_close(checkpoint, 0);

    // The lock is gone with the close, and the end of the run deletes the file under a lock.
    struct checkpoint *next_checkpoint = open_run(0);
    wrong_count += (next_checkpoint == NULL);
    wrong_count += (test_files_are((is_new != 0) ? FIRST_LINE "0,b\n" : STOPPED_TEXT "0,b\n") == 0);
    wrong_count += checkpoint_close(next_checkpoint, 1);
    wrong_count += unlocked_count;
    failures += test_files_report("the second start", wrong_count, NULL, names[i]);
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
  struct checkpoint *checkpoint = open_run(1);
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
  wrong_count += (child < 0);
  wrong_count += (read(descriptors[0], &byte, 1) != 1);
  (void)close(descriptors[0]); // It was only read.
  wrong_count += refuse_both();
  int failures = test_files_report("checkpoint_create() and checkpoint_resume()", wrong_count, STOPPED_TEXT, "another program has the file");
  if (child > 0) {
    int status = 0;
    wrong_count = (kill(child, SIGKILL) != 0);
    wrong_count += (waitpid(child, &status, 0) != child);
  }
  struct checkpoint *checkpoint = open_run(0);
  wrong_count += (checkpoint == NULL);
  wrong_count += checkpoint_close(checkpoint, 0);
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
  wrong_count += __real_file_lock(stream);
  wrong_count += kept_messages_start();
  wrong_count += (open_run(1) != NULL);
  wrong_count += (kept_messages_are(IN_USE_MESSAGE) == 0);

  // Under the run's own name, it can be compared.
  wrong_count += (__real_rename(TEST_NEW_PATH, TEST_PATH) != 0);
  wrong_count += (fclose(stream) != 0);
  int failures = test_files_report("checkpoint_create()", wrong_count, OTHER_TEXT, "another program writes its first lines");

  wrong_count = write_files(OTHER_TEXT, STOPPED_TEXT);
  unlocked_count = 0;
  struct checkpoint *checkpoint = open_run(1);
  wrong_count += (checkpoint == NULL);
  wrong_count += checkpoint_close(checkpoint, 0);
  wrong_count += unlocked_count;
  return failures + test_files_report("checkpoint_create()", wrong_count, FIRST_LINE, "a stop has left longer first lines");
}

/**
 * End the run of the other program: its file is deleted.
 *
 * @return int
 *   How many things were wrong.
 */
static int end_run(void) {
  return (unlink(TEST_PATH) != 0);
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
  int wrong_count = (unlink(TEST_PATH) != 0);
  return wrong_count + (symlink("/dev/null", TEST_PATH) != 0);
}

/**
 * Give the new file of the other program its name.
 *
 * @return int
 *   How many things were wrong.
 */
static int name_new_file(void) {
  return (__real_rename(TEST_NEW_PATH, TEST_PATH) != 0);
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
  return (write_status < 0) || (close_status != 0);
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
  plan = (struct call_plan){.call = 1, .program = add_late_part};
  struct checkpoint *checkpoint = open_run(0);
  wrong_count += (plan.call_count != plan.call);
  wrong_count += plan.wrong_count;
  plan = (struct call_plan){.call = 0};
  wrong_count += checkpoint_add(checkpoint, 0, cells, 1);
  wrong_count += checkpoint_close(checkpoint, 0);
  return test_files_report("checkpoint_resume()", wrong_count, STOPPED_TEXT "2,late\n0,b\n", "another program adds a part just before the lock");
}

/**
 * Something that happens between the opening of a file and its lock.
 */
struct lock_case {

  /**
   * What it is.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The text of the incomplete file before; NULL for none.
   *
   * @var const char *new_text.
   */
  const char *new_text;

  /**
   * The text of the run's file before; NULL for none.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * 1 for a new run, and 0 for one that goes on.
   *
   * @var int is_new.
   */
  int is_new;

  /**
   * What happens, and at which lock.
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
   * The text of the run's file afterwards; NULL for no file.
   *
   * @var const char *expected_text.
   */
  const char *expected_text;
};

/**
 * Check what happens between the opening of a file and its lock, and that a run is refused
 * without a lock or a name. A new run locks the incomplete file first, and then the earlier
 * one.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_late_locks(void) {
  static const char lock_error[] = MESSAGE_START "cannot lock '" TEST_PATH "': Input/output error.\n";
  static const char write_error[] = MESSAGE_START "cannot write '" TEST_PATH "': Input/output error.\n";
  static const struct lock_case cases[] = {
    {"to go on: the other run ends", NULL, STOPPED_TEXT, 0, {.call = 1, .program = end_run}, IN_USE_MESSAGE, NULL},
    {"to go on: another run begins", NULL, STOPPED_TEXT, 0, {.call = 1, .program = start_run}, IN_USE_MESSAGE, OTHER_TEXT},
    {"to go on: the path leads to another drive", NULL, STOPPED_TEXT, 0, {.call = 1, .program = link_other_drive}, IN_USE_MESSAGE, ""},
    {"a new run: another new one gets its name", OTHER_TEXT, NULL, 1, {.call = 1, .program = name_new_file}, IN_USE_MESSAGE, OTHER_TEXT},
    {"a new run: the earlier one ends", NULL, STOPPED_TEXT, 1, {.call = 2, .program = end_run}, IN_USE_MESSAGE, NULL},
    {"a new run: another one begins", NULL, STOPPED_TEXT, 1, {.call = 2, .program = start_run}, IN_USE_MESSAGE, OTHER_TEXT},
    {"to go on: the lock fails", NULL, STOPPED_TEXT, 0, {.call = 1, .error = EIO}, lock_error, STOPPED_TEXT},
    {"a new run: the lock fails", NULL, STOPPED_TEXT, 1, {.call = 2, .error = EIO}, lock_error, STOPPED_TEXT},
    {"a new run: it doesn't get its name", NULL, STOPPED_TEXT, 1, {.call = 2, .rename_error = EIO}, write_error, STOPPED_TEXT},
  };
  int failures = 0;
  for (size_t i = 0; i < (sizeof(cases) / sizeof(cases[0])); i++) {
    int before_count = test_files_open_descriptor_count();
    int wrong_count = write_files(cases[i].new_text, cases[i].text);
    unlocked_count = 0;
    plan = cases[i].plan;
    wrong_count += kept_messages_start();
    wrong_count += (open_run(cases[i].is_new) != NULL);
    wrong_count += (kept_messages_are(cases[i].message) == 0);
    wrong_count += (plan.call_count != plan.call);
    wrong_count += plan.wrong_count;
    wrong_count += unlocked_count;
    plan = (struct call_plan){.call = 0};
    int after_count = test_files_open_descriptor_count();
    wrong_count += test_files_file_stayed_open(before_count, after_count);
    failures += test_files_report("a lock that comes too late", wrong_count, cases[i].expected_text, cases[i].name);
  }
  return failures;
}

/** {@inheritdoc} */
int run_lock_unit_tests(void) {
  int failures = run_checked(check_second_start);
  failures += run_checked(check_other_program);
  failures += run_checked(check_incomplete_file);
  failures += run_checked(check_late_locks);
  return failures + run_checked(check_late_part);
}
