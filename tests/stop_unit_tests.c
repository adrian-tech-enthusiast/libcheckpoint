/**
 * @file stop_unit_tests.c
 * @brief Tests whole runs that are stopped, by their own program or by a signal, and go on.
 */

/**
 * For clock_gettime(), fork(), kill(), nanosleep(), pause() and waitpid(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <prng.h>
#include <strutils.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "stop_unit_tests.h"
#include "test_files.h"

/**
 * How many parts the runs have: one that is stopped after each number of them, and one
 * whose program is killed.
 */
#define SHORT_COUNT 40
#define LONG_COUNT 1000

/**
 * How often the program is killed.
 */
#define KILL_COUNT 300

/**
 * The nanoseconds of a second.
 */
#define SECOND 1000000000L

/**
 * The room for a number as a text.
 */
#define NUMBER_SIZE 40

/**
 * What the runs depend on.
 */
static const struct checkpoint_value test_values[] = {{"formula", "1/(n+3)"}};

/**
 * Calculate the result of a part. Most of them have no short decimal form.
 *
 * @param size_t part
 *   The part.
 *
 * @return double
 *   The result.
 */
static double calculate_part(size_t part) {
  return 1.0 / ((double)part + 3.0);
}

/**
 * Take the result of a part from its cell: a checkpoint_taker.
 *
 * @param size_t part
 *   The part.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 * @param void *context
 *   The results of all parts.
 *
 * @return int
 *   0 when it is a number; otherwise 1.
 */
static int take_result(size_t part, const char *const *cells, size_t cell_count, void *context) {
  double *results = context;
  return (cell_count == 1) ? st_parse_double(cells[0], &results[part]) : 1;
}

/**
 * Calculate the parts of a run that are missing, or the first of them.
 *
 * @param size_t part_count
 *   How many parts the run has.
 * @param size_t limit
 *   The most parts to calculate now.
 * @param double *results
 *   Receives the results of every part that is finished.
 *
 * @return size_t
 *   How many parts are finished now. The run's file is deleted when these are all, and
 *   stays otherwise. SIZE_MAX after a failure.
 */
static size_t go_on(size_t part_count, size_t limit, double *results) {
  static int is_finished[LONG_COUNT];
  const struct checkpoint_run run = {.path = TEST_PATH, .values = test_values, .value_count = 1, .part_count = part_count, .max_cell_count = 1};
  size_t finished_count = 0;
  enum checkpoint_status status = checkpoint_count(TEST_PATH, &finished_count);
  struct checkpoint *checkpoint = NULL;
  for (size_t part = 0; part < part_count; part++) {
    is_finished[part] = 0;
  }
  if (status == CHECKPOINT_NONE) {
    checkpoint = checkpoint_create(&run);
  } else {
    checkpoint = checkpoint_resume(&run, take_result, results, is_finished);
  }
  int add_status = (checkpoint == NULL) ? 1 : 0;
  size_t added_count = 0;
  for (size_t part = 0; (part < part_count) && (added_count < limit) && (add_status == 0); part++) {
    if (is_finished[part] == 0) {
      char number[NUMBER_SIZE];
      results[part] = calculate_part(part);
      (void)snprintf(number, sizeof(number), "%.17g", results[part]);
      const char *const cells[] = {number};
      add_status = checkpoint_add(checkpoint, part, cells, 1);
      added_count++;
    }
  }
  finished_count += added_count;
  int close_status = checkpoint_close(checkpoint, finished_count == part_count);
  return ((add_status == 0) && (close_status == 0)) ? finished_count : SIZE_MAX;
}

/**
 * Check a run that is stopped after each number of parts, and goes on until it is complete.
 *
 * @param const double *expected
 *   The results of a run without a stop.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_stopped_runs(const double *expected) {
  int failures = 0;
  for (size_t limit = 1; limit <= SHORT_COUNT; limit++) {
    double results[SHORT_COUNT] = {0.0};
    size_t finished_count = 0;
    size_t start_count = (SHORT_COUNT + limit - 1) / limit;
    size_t wrong_starts = 0;
    for (size_t i = 0; i < start_count; i++) {
      wrong_starts += (finished_count != i * limit);
      finished_count = go_on(SHORT_COUNT, limit, results);
    }
    char name[80];
    (void)snprintf(name, sizeof(name), "a run that is stopped after every %zu parts", limit);
    failures += unit_test_identical(name, results, expected, SHORT_COUNT);
    int wrong_count = (finished_count != SHORT_COUNT) || (wrong_starts > 0);
    failures += test_files_report("checkpoint_close()", wrong_count, NULL, "no part is calculated twice, and the file is gone");
  }
  return failures;
}

/**
 * Let a program of its own go on with the long run, and kill it a moment later.
 *
 * @param long wait
 *   The moment, in nanoseconds. With -1, the program ends by itself after some parts.
 *
 * @return int
 *   0 when it was killed, or had finished some parts; 1 when one of its calls failed.
 */
static int kill_run(long wait) {
  (void)fflush(NULL); // Otherwise both programs would print what still waits.
  pid_t child = fork();
  if (child < 0) {
    return 1;
  }
  if (child == 0) {
    static double results[LONG_COUNT];
    // It ends by itself after some parts, so that a run lasts for many kills.
    size_t finished_count = go_on(LONG_COUNT, LONG_COUNT / 20, results);

    // It must never return to the tests. Another signal tells the parent of a failure.
    pid_t itself = getpid();
    (void)kill(itself, (finished_count == SIZE_MAX) ? SIGTERM : SIGKILL);
    for (;;) {
      (void)pause();
    }
  }
  if (wait >= 0) {
    const struct timespec duration = {.tv_sec = wait / SECOND, .tv_nsec = wait % SECOND};
    (void)nanosleep(&duration, NULL);
    (void)kill(child, SIGKILL); // It may have ended already.
  }
  int status = 0;
  pid_t ended = waitpid(child, &status, 0);
  int is_killed = (WIFSIGNALED(status) != 0) && (WTERMSIG(status) == SIGKILL);
  return ((ended == child) && (is_killed != 0)) ? 0 : 1;
}

/**
 * Measure how long a program lives that ends by itself. Under a sanitizer or Valgrind, it
 * is many times longer than without.
 *
 * @return long
 *   The nanoseconds; 0 when the program failed.
 */
static long measure_program(void) {
  struct timespec start = {.tv_sec = 0};
  struct timespec end = {.tv_sec = 0};
  int start_status = clock_gettime(CLOCK_MONOTONIC, &start);
  int run_status = kill_run(-1);
  int end_status = clock_gettime(CLOCK_MONOTONIC, &end);
  if ((start_status != 0) || (run_status != 0) || (end_status != 0)) {
    return 0;
  }
  return (long)(end.tv_sec - start.tv_sec) * SECOND + (end.tv_nsec - start.tv_nsec);
}

/**
 * Choose the random moments before the first program begins, so that no program has a copy
 * of the generator.
 *
 * @param double *moments
 *   Receives KILL_COUNT numbers from 0 to 2: how much of a program's time goes by before it
 *   is killed. With 1 or more, it often ends by itself.
 *
 * @return int
 *   0 on success; otherwise 1.
 */
static int choose_moments(double *moments) {
  struct prng *prng = prng_create(7);
  if (prng == NULL) {
    return 1;
  }
  for (size_t i = 0; i < KILL_COUNT; i++) {
    moments[i] = 2.0 * prng_next_double(prng);
  }
  prng_destroy(prng);
  return 0;
}

/**
 * Check runs whose program is killed at random moments. Whenever a run has all its parts,
 * its results are compared, and the next run begins.
 *
 * @param const double *expected
 *   The results of a run without a stop.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_killed_runs(const double *expected) {
  static double results[LONG_COUNT];
  double moments[KILL_COUNT];
  int moment_status = choose_moments(moments);
  long program_time = measure_program();
  int wrong_count = (moment_status != 0) || (program_time == 0);
  size_t last_count = 0;
  size_t kills_with_parts = 0;
  int run_count = 1;
  for (int i = 0; i < KILL_COUNT; i++) {
    double moment = moments[i] * (double)program_time;
    wrong_count += kill_run((long)moment);
    size_t count = 0;
    enum checkpoint_status status = checkpoint_count(TEST_PATH, &count);

    // Without a file, the program had no time to begin, or it has ended the run.
    wrong_count += (status == CHECKPOINT_FAILURE) || ((status == CHECKPOINT_STOPPED) && (count < last_count));
    run_count += (status == CHECKPOINT_NONE) && (last_count > 0);
    last_count = (status == CHECKPOINT_STOPPED) ? count : 0;
    kills_with_parts += (last_count > 0);
  }
  size_t finished_count = go_on(LONG_COUNT, LONG_COUNT, results);
  printf("The program was killed %d times in %d runs, %zu times with finished parts in the file.\n", KILL_COUNT, run_count, kills_with_parts);
  int failures = unit_test_report("checkpoint_resume()", (wrong_count == 0) && (kills_with_parts > KILL_COUNT / 4), "a program that is killed at random moments loses no part");
  failures += unit_test_identical("the results after all kills", results, expected, LONG_COUNT);
  return failures + test_files_report("checkpoint_close()", finished_count != LONG_COUNT, NULL, "the killed run is complete, and its file is gone");
}

/** {@inheritdoc} */
int run_stop_unit_tests(void) {
  int before_count = test_files_open_descriptor_count();
  static double expected[LONG_COUNT];
  for (size_t part = 0; part < LONG_COUNT; part++) {
    expected[part] = calculate_part(part);
  }
  int prepare_status = test_files_prepare();
  int failures = unit_test_report("mkdir()", prepare_status == 0, "the folder of the tests");
  failures += check_stopped_runs(expected);
  failures += check_killed_runs(expected);
  int after_count = test_files_open_descriptor_count();
  failures += test_files_file_stayed_open(before_count, after_count);
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
