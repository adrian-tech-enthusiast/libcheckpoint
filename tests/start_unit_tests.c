/**
 * @file start_unit_tests.c
 * @brief Tests how a run starts, and what becomes of what stands at its paths.
 */

/**
 * For alarm() and the functions for links, pipes and permissions, which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "kept_messages.h"
#include "planned_calls.h"
#include "start_unit_tests.h"
#include "test_files.h"

/**
 * The lines at the top of the run's file, and an earlier file with parts.
 */
#define FIRST_LINE "seed: 7\n"
#define EARLIER_TEXT FIRST_LINE "1,a\n2,b\n"

/**
 * A file that belongs to somebody else, and what it holds.
 */
#define LETTER_NAME "letter.txt"
#define LETTER_PATH TEST_FOLDER "/" LETTER_NAME
#define LETTER_TEXT "Dear friend\n"

/**
 * What every message of the library begins with: its level and the source.
 */
#define MESSAGE_START "ERROR checkpoint: "

/**
 * The messages of the refused starts.
 */
#define THERE_MESSAGE MESSAGE_START "'" TEST_PATH "' is there already. checkpoint_resume() goes on with it, and checkpoint_overwrite() replaces it.\n"
#define DRAFT_MESSAGE MESSAGE_START "cannot start the '.unfinished' file of '" TEST_PATH "': "

/**
 * The warning for a drive without locks.
 */
#define NO_LOCK_MESSAGE "WARNING checkpoint: '" TEST_PATH "' has no lock, because its drive gives none. Another program that uses it isn't noticed.\n"

/**
 * After how many seconds a call that waits ends the tests.
 */
#define WAIT_LIMIT 10

/**
 * What the tests' run depends on.
 */
static const struct checkpoint_value test_values[] = {{"seed", "7"}};

/**
 * The tests' run.
 */
static const struct checkpoint_run test_run = {.path = TEST_PATH, .values = test_values, .value_count = 1, .part_count = 3, .max_cell_count = 1};

/**
 * Take a part, whatever its cells are.
 *
 * @param size_t part
 *   The part's number.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 * @param void *context
 *   Nothing.
 *
 * @return int
 *   0.
 */
static int take_every_part(size_t part, const char *const *cells, size_t cell_count, void *context) {
  (void)part;
  (void)cells;
  (void)cell_count;
  (void)context;
  return 0;
}

/**
 * Start a run where there is a file already: checkpoint_create() refuses it, also an empty one.
 *
 * @return int
 *   The number of failures.
 */
static int check_earlier_file(void) {
  static const char *const texts[] = {EARLIER_TEXT, ""};
  int failures = 0;
  for (size_t i = 0; i < sizeof(texts) / sizeof(texts[0]); i++) {
    int wrong_count = test_files_write(texts[i]);
    wrong_count += kept_messages_start();
    wrong_count += checkpoint_create(&test_run) != NULL;
    wrong_count += !kept_messages_are(THERE_MESSAGE);
    failures += test_files_report("checkpoint_create()", wrong_count, texts[i], "a file that is there stays");
  }
  return failures;
}

/**
 * Start runs with checkpoint_overwrite(), with an earlier file and without one.
 *
 * @return int
 *   The number of failures.
 */
static int check_overwrite(void) {
  static const char *const cells[] = {"c"};
  static const char *const names[] = {"it replaces an earlier file", "it needs no earlier file"};
  int failures = 0;
  int wrong_count = test_files_write(EARLIER_TEXT);
  for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
    planned_calls_start((struct call_plan){.lock_number = 0});
    struct checkpoint *checkpoint = checkpoint_overwrite(&test_run);
    struct call_report report = planned_calls_stop();
    wrong_count += report.unsynced_count != 0 || report.unlocked_count != 0;
    // Part 1 was in the earlier file, and this run doesn't know it.
    wrong_count += checkpoint_add(checkpoint, 1, cells, 1);
    wrong_count += checkpoint_close(checkpoint);
    failures += test_files_report("checkpoint_overwrite()", wrong_count, FIRST_LINE "1,c\n", names[i]);
    wrong_count = test_files_prepare();
  }
  return failures;
}

/**
 * Start a run: its first lines have to be on the disk before the file gets its name. Otherwise
 * a power failure could leave an empty file, which no run can go on with.
 *
 * @return int
 *   The number of failures.
 */
static int check_disk_before_name(void) {
  int wrong_count = test_files_prepare();
  planned_calls_start((struct call_plan){.lock_number = 0});
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  struct call_report report = planned_calls_stop();
  wrong_count += checkpoint == NULL || report.unsynced_count != 0;
  int failures = test_files_report("checkpoint_create()", wrong_count, FIRST_LINE, "the file is on the disk before it gets its name");
  int close_status = checkpoint_close(checkpoint);
  return failures + unit_test_report("checkpoint_close()", close_status == 0, "the file of the last check");
}

/**
 * Start runs where the path is a link to somebody else's file. The link can be replaced, and
 * the file behind it has to stay.
 *
 * @return int
 *   The number of failures.
 */
static int check_link_at_the_path(void) {
  int wrong_count = test_files_prepare() + test_files_write_to(LETTER_PATH, LETTER_TEXT);
  wrong_count += symlink(LETTER_NAME, TEST_PATH) != 0;
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_create(&test_run) != NULL;
  wrong_count += !kept_messages_are(THERE_MESSAGE);
  int failures = test_files_report("checkpoint_create()", wrong_count, LETTER_TEXT, "a link to a file stays");

  struct checkpoint *checkpoint = checkpoint_overwrite(&test_run);
  wrong_count = checkpoint == NULL;
  wrong_count += !test_files_hold(LETTER_PATH, LETTER_TEXT);
  failures += test_files_report("checkpoint_overwrite()", wrong_count, FIRST_LINE, "it replaces a link, and not the file behind it");
  wrong_count = checkpoint_close(checkpoint);
  wrong_count += unlink(LETTER_PATH) != 0;
  return failures + test_files_report("checkpoint_close()", wrong_count, NULL, "it deletes the file, and not the letter");
}

/**
 * Start a run where the path is a link that leads to no file.
 *
 * @return int
 *   The number of failures.
 */
static int check_link_to_nothing(void) {
  int wrong_count = test_files_prepare();
  wrong_count += symlink("no-such-file.txt", TEST_PATH) != 0;
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  struct stat information = {.st_mode = 0};
  wrong_count += lstat(TEST_PATH, &information) != 0 || S_ISREG(information.st_mode) == 0;
  int failures = test_files_report("checkpoint_create()", wrong_count, FIRST_LINE, "a link that leads to no file is replaced");
  int close_status = checkpoint_close(checkpoint);
  return failures + unit_test_report("checkpoint_close()", close_status == 0, "the file of the last check");
}

/**
 * Start a run where the unfinished name is a link to somebody else's file.
 *
 * @return int
 *   The number of failures.
 */
static int check_link_at_the_unfinished_name(void) {
  int wrong_count = test_files_prepare() + test_files_write_to(LETTER_PATH, LETTER_TEXT);
  wrong_count += symlink(LETTER_NAME, TEST_NEW_PATH) != 0;
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_create(&test_run) != NULL;
  wrong_count += !kept_messages_are(DRAFT_MESSAGE "Too many levels of symbolic links.\n");
  wrong_count += !test_files_hold(LETTER_PATH, LETTER_TEXT);
  wrong_count += unlink(LETTER_PATH) != 0;
  wrong_count += unlink(TEST_NEW_PATH) != 0;
  return test_files_report("checkpoint_create()", wrong_count, NULL, "nothing is written behind a link at the unfinished name");
}

/**
 * Replace a file that only its owner may read. Nobody else may read the new one either.
 *
 * @return int
 *   The number of failures.
 */
static int check_permissions(void) {
  int wrong_count = test_files_write(EARLIER_TEXT);
  wrong_count += chmod(TEST_PATH, S_IRUSR | S_IWUSR) != 0;
  struct checkpoint *checkpoint = checkpoint_overwrite(&test_run);
  struct stat information = {.st_mode = 0};
  wrong_count += stat(TEST_PATH, &information) != 0;
  wrong_count += (information.st_mode & (S_IRWXU | S_IRWXG | S_IRWXO)) != (S_IRUSR | S_IWUSR);
  int failures = test_files_report("checkpoint_overwrite()", wrong_count, FIRST_LINE, "the new file has the permissions of the earlier one");
  int close_status = checkpoint_close(checkpoint);
  return failures + unit_test_report("checkpoint_close()", close_status == 0, "the file of the last check");
}

/**
 * Tell whether a pipe is still there, and take it away.
 *
 * @param const char *path
 *   Its path.
 *
 * @return int
 *   0 when it was; otherwise 1.
 */
static int remove_pipe(const char *path) {
  struct stat information = {.st_mode = 0};
  int status = lstat(path, &information);
  int is_pipe = status == 0 && S_ISFIFO(information.st_mode);
  int unlink_status = unlink(path);
  return (is_pipe != 0 && unlink_status == 0) ? 0 : 1;
}

/**
 * Call each function that opens a file with a pipe that nobody has open. None may wait for its
 * other end, and the pipe stays.
 *
 * @return int
 *   The number of failures.
 */
static int check_pipe_at_the_path(void) {
  static const char seek_message[] = MESSAGE_START "cannot open '" TEST_PATH "': Illegal seek.\n";
  static const char draft_message[] = DRAFT_MESSAGE "Invalid argument.\n";
  char expected[1024];
  (void)snprintf(expected, sizeof(expected), "%s%s%s%s", seek_message, seek_message, draft_message, draft_message);
  size_t count = 99;
  int wrong_count = test_files_prepare();
  wrong_count += mkfifo(TEST_PATH, S_IRUSR | S_IWUSR) != 0;
  wrong_count += kept_messages_start();
  (void)alarm(WAIT_LIMIT); // It ends the tests when a call waits.
  wrong_count += checkpoint_count(TEST_PATH, &count) != CHECKPOINT_FAILURE;
  wrong_count += checkpoint_resume(&test_run, take_every_part, NULL) != NULL;
  wrong_count += checkpoint_create(&test_run) != NULL;
  wrong_count += checkpoint_overwrite(&test_run) != NULL;
  (void)alarm(0); // Nothing waits any more.
  wrong_count += count != 0;
  wrong_count += !kept_messages_are(expected);
  wrong_count += remove_pipe(TEST_PATH);
  return test_files_report("four functions", wrong_count, NULL, "a pipe in the place of the file is refused at once, and stays");
}

/**
 * Start a run where the unfinished name is a pipe.
 *
 * @param int is_read
 *   1 when somebody reads the pipe, and 0 when nobody does.
 * @param const char *name
 *   The name of the check.
 *
 * @return int
 *   The number of failures.
 */
static int check_pipe_at_the_unfinished_name(int is_read, const char *name) {
  int wrong_count = test_files_prepare();
  wrong_count += mkfifo(TEST_NEW_PATH, S_IRUSR | S_IWUSR) != 0;
  int reading_end = (is_read != 0) ? open(TEST_NEW_PATH, O_RDONLY | O_NONBLOCK) : -1;
  wrong_count += kept_messages_start();
  (void)alarm(WAIT_LIMIT); // As above.
  wrong_count += checkpoint_create(&test_run) != NULL;
  (void)alarm(0); // As above.
  wrong_count += !kept_messages_are(DRAFT_MESSAGE "Invalid argument.\n");
  if (is_read != 0) {
    wrong_count += close(reading_end) != 0;
  }
  wrong_count += remove_pipe(TEST_NEW_PATH);
  return test_files_report("checkpoint_create()", wrong_count, NULL, name);
}

/**
 * Start a run, go on with it, and replace it, all on a drive that has no locks. Each one works,
 * and warns once.
 *
 * @return int
 *   The number of failures.
 */
static int check_drive_without_locks(void) {
  static const char *const cells[] = {"a"};
  const struct call_plan no_locks = {.lock_number = 1, .lock_error = ENOLCK};
  int wrong_count = test_files_prepare();
  planned_calls_start(no_locks);
  wrong_count += kept_messages_start();
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  wrong_count += checkpoint_add(checkpoint, 1, cells, 1);
  wrong_count += checkpoint_close(checkpoint);
  wrong_count += !kept_messages_are(NO_LOCK_MESSAGE);
  int failures = test_files_report("checkpoint_create()", wrong_count, FIRST_LINE "1,a\n", "a drive without locks is no obstacle, and there is a warning");

  wrong_count = kept_messages_start();
  checkpoint = checkpoint_resume(&test_run, take_every_part, NULL);
  wrong_count += checkpoint_add(checkpoint, 0, cells, 1);
  wrong_count += checkpoint_close(checkpoint);
  wrong_count += !kept_messages_are(NO_LOCK_MESSAGE);
  failures += test_files_report("checkpoint_resume()", wrong_count, FIRST_LINE "1,a\n0,a\n", "a drive without locks is no obstacle, and there is a warning");

  wrong_count = kept_messages_start();
  checkpoint = checkpoint_overwrite(&test_run);
  wrong_count += checkpoint_add(checkpoint, 2, cells, 1);
  wrong_count += checkpoint_close(checkpoint);
  wrong_count += !kept_messages_are(NO_LOCK_MESSAGE);
  (void)planned_calls_stop(); // Without locks, there is nothing to count.
  return failures + test_files_report("checkpoint_overwrite()", wrong_count, FIRST_LINE "2,a\n", "a drive without locks is no obstacle, and there is one warning");
}

/** {@inheritdoc} */
int run_start_unit_tests(void) {
  int failures = check_earlier_file();
  failures += check_overwrite();
  failures += check_disk_before_name();
  failures += check_link_at_the_path();
  failures += check_link_to_nothing();
  failures += check_link_at_the_unfinished_name();
  failures += check_permissions();
  failures += check_pipe_at_the_path();
  failures += check_pipe_at_the_unfinished_name(0, "a pipe with the unfinished name that nobody reads is refused at once, and stays");
  failures += check_pipe_at_the_unfinished_name(1, "a pipe with the unfinished name that somebody reads stays too");
  failures += check_drive_without_locks();
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
