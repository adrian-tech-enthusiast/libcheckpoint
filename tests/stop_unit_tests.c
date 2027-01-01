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
 * @file stop_unit_tests.c
 * @brief Tests whole runs that are stopped, by their own program or by a signal, and go on.
 */

/**
 * For clock_gettime(), fork(), kill(), nanosleep(), pause() and waitpid(), which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <prng.h>
#include <str_number.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "stop_unit_tests.h"

/**
 * The room for the name of a check.
 */
#define NAME_SIZE 120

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
 * Take the result of a part from its cell: a checkpoint_take_function.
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
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when it is a number; otherwise CHECKPOINT_WRONG_FORM.
 */
static enum checkpoint_status take_result(size_t part, const char *const *cells, size_t cell_count, void *context) {
  double *results = context;
  if (cell_count != 1) {
    return CHECKPOINT_WRONG_FORM;
  }
  enum str_status status = str_parse_double(cells[0], &results[part]);
  return (status == STR_OK) ? CHECKPOINT_OK : CHECKPOINT_WRONG_FORM;
}

/**
 * Calculate a part, and add it.
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part
 *   The part.
 * @param double *results
 *   Receives the result in its place.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_OK when the part is in the file.
 */
static enum checkpoint_status add_result(struct checkpoint *checkpoint, size_t part, double *results) {
  char number[NUMBER_SIZE];
  results[part] = calculate_part(part);
  (void)snprintf(number, sizeof(number), "%.17g", results[part]); // It fits.
  const char *const cells[] = {number};
  return checkpoint_add(checkpoint, part, cells, 1, NULL);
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
  const struct checkpoint_run run = {.path = TEST_PATH, .values = test_values, .value_count = 1, .part_count = part_count, .max_cell_count = 1, .lock = CHECKPOINT_LOCK_NEEDED};
  size_t finished_count = 0;
  enum checkpoint_count_status file_status = checkpoint_count(TEST_PATH, &finished_count, NULL);
  struct checkpoint *checkpoint = (file_status == CHECKPOINT_NO_FILE) ? checkpoint_create(&run, NULL) : checkpoint_resume(&run, take_result, results, NULL);
  if (checkpoint == NULL) {
    return SIZE_MAX;
  }
  enum checkpoint_status status = CHECKPOINT_OK;
  size_t stop_count = finished_count + limit;
  for (size_t part = 0; part < part_count && finished_count < stop_count && status == CHECKPOINT_OK; part++) {
    if (!checkpoint_has_part(checkpoint, part)) {
      status = add_result(checkpoint, part, results);
      finished_count++;
    }
  }
  enum checkpoint_status end_status = (finished_count == part_count) ? checkpoint_finish(&checkpoint, NULL) : checkpoint_close(&checkpoint, NULL);
  return (status == CHECKPOINT_OK && end_status == CHECKPOINT_OK) ? finished_count : SIZE_MAX;
}

/**
 * Go on with a run until it is complete.
 *
 * @param size_t limit
 *   After how many parts it is stopped each time.
 * @param double *results
 *   Receives the results of its SHORT_COUNT parts.
 *
 * @return size_t
 *   How many starts found another number of finished parts than the stop before had left.
 */
static size_t run_in_steps(size_t limit, double *results) {
  size_t finished_count = 0;
  size_t step_count = (SHORT_COUNT + limit - 1) / limit;
  size_t wrong_count = 0;
  for (size_t i = 0; i < step_count; i++) {
    wrong_count += (finished_count != i * limit);
    finished_count = go_on(SHORT_COUNT, limit, results);
  }
  return wrong_count + (finished_count != SHORT_COUNT);
}

/**
 * Check a run that is stopped after each number of parts, and goes on until it is complete.
 *
 * @param const double *expected
 *   The results of a run without a stop.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_stopped_runs(const double *expected) {
  size_t failure_count = 0;
  for (size_t limit = 1; limit <= SHORT_COUNT; limit++) {
    double results[SHORT_COUNT] = {0.0};
    char name[NAME_SIZE];
    (void)snprintf(name, sizeof(name), "a run that is stopped after every %zu parts", limit); // It fits.
    size_t wrong_count = run_in_steps(limit, results);
    failure_count += unit_test_identical(name, results, expected, SHORT_COUNT);
    (void)snprintf(name, sizeof(name), "with at most %zu parts at a time, none is calculated twice, and the file is gone", limit); // It fits.
    failure_count += checked_files_report("checkpoint_finish()", wrong_count, NULL, name);
  }
  return failure_count;
}

/**
 * Be the program that is killed: go on with the long run, and end by a signal. It never returns
 * to the tests.
 */
static void run_until_killed(void) {
  static double results[LONG_COUNT];

  // It ends by itself after some parts, so that a run lasts for many kills.
  size_t finished_count = go_on(LONG_COUNT, LONG_COUNT / 20, results);

  // Another signal tells the parent of a failure.
  pid_t itself = getpid();
  (void)kill(itself, (finished_count == SIZE_MAX) ? SIGTERM : SIGKILL);

  // pause() comes back after a signal that is handled, and always with -1.
  int pause_status = -1;
  while (pause_status == -1) {
    pause_status = pause();
  }
}

/**
 * Start a program of its own that goes on with the long run.
 *
 * @return pid_t
 *   Its number, which wait_for_end() needs; -1 when it can't be started.
 */
static pid_t start_program(void) {
  (void)fflush(NULL); // Otherwise both programs would print what still waits.
  pid_t child = fork();
  if (child == 0) {
    run_until_killed();
  }
  return child;
}

/**
 * Wait until a program has ended.
 *
 * @param pid_t child
 *   Its number.
 *
 * @return size_t
 *   0 when it was killed, or had finished some parts; 1 when one of its calls failed.
 */
static size_t wait_for_end(pid_t child) {
  int status = 0;
  pid_t ended = waitpid(child, &status, 0);
  bool is_killed = WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL;
  return (child > 0 && ended == child && is_killed) ? 0 : 1;
}

/**
 * Let a program go on with the long run, and kill it a moment later.
 *
 * @param long wait
 *   The moment, in nanoseconds.
 *
 * @return size_t
 *   What wait_for_end() gives.
 */
static size_t kill_program(long wait) {
  const struct timespec duration = {.tv_sec = wait / SECOND, .tv_nsec = wait % SECOND};
  pid_t child = start_program();
  if (child < 0) {
    return 1;
  }
  (void)nanosleep(&duration, NULL);
  (void)kill(child, SIGKILL); // It may have ended already.
  return wait_for_end(child);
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
  pid_t child = start_program();
  size_t run_status = wait_for_end(child);
  int end_status = clock_gettime(CLOCK_MONOTONIC, &end);
  if (start_status != 0 || run_status != 0 || end_status != 0) {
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
 * @return size_t
 *   0 on success; otherwise 1.
 */
static size_t choose_moments(double *moments) {
  struct prng prng = prng_start(7);
  for (size_t i = 0; i < KILL_COUNT; i++) {
    moments[i] = 2.0 * prng_next_double(&prng);
  }
  return 0;
}

/**
 * What the file showed after each kill.
 */
struct kill_tally {

  /**
   * How many parts the file had after the latest one; 0 without a file.
   *
   * @var size_t part_count.
   */
  size_t part_count;

  /**
   * How often the file had parts.
   *
   * @var size_t kills_with_parts.
   */
  size_t kills_with_parts;

  /**
   * How many runs were begun.
   *
   * @var size_t run_count.
   */
  size_t run_count;

  /**
   * How many things were wrong.
   *
   * @var size_t wrong_count.
   */
  size_t wrong_count;
};

/**
 * Look at the file after a kill. It has at least the parts from before. Without a file, the
 * program had no time to begin, or it has ended the run.
 *
 * @param struct kill_tally *tally
 *   What the file showed so far.
 */
static void look_at_file(struct kill_tally *tally) {
  size_t count = 0;
  enum checkpoint_count_status status = checkpoint_count(TEST_PATH, &count, NULL);
  tally->wrong_count += (status == CHECKPOINT_COUNT_FAILED);
  tally->wrong_count += status == CHECKPOINT_STOPPED_RUN && count < tally->part_count;
  tally->run_count += status == CHECKPOINT_NO_FILE && tally->part_count > 0;
  tally->kills_with_parts += (count > 0);
  tally->part_count = count;
}

/**
 * Check runs whose program is killed at random moments, and complete the last one.
 *
 * @param const double *expected
 *   The results of a run without a stop.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_killed_runs(const double *expected) {
  static double results[LONG_COUNT];
  double moments[KILL_COUNT];
  struct kill_tally tally = {.run_count = 1};
  checked_files_clear();
  tally.wrong_count += choose_moments(moments);
  long program_time = measure_program();
  tally.wrong_count += (program_time == 0);
  for (size_t i = 0; i < KILL_COUNT; i++) {
    double moment = moments[i] * (double)program_time;
    tally.wrong_count += kill_program((long)moment);
    look_at_file(&tally);
  }
  size_t finished_count = go_on(LONG_COUNT, LONG_COUNT, results);
  printf("The program was killed %d times in %zu runs, %zu times with finished parts in the file.\n", KILL_COUNT, tally.run_count, tally.kills_with_parts);
  size_t failure_count = unit_test_report("checkpoint_resume()", "a program that is killed at random moments loses no part", tally.wrong_count == 0 && tally.kills_with_parts > KILL_COUNT / 4);
  failure_count += unit_test_identical("the results after all kills", results, expected, LONG_COUNT);
  return failure_count + checked_files_report("checkpoint_finish()", finished_count != LONG_COUNT, NULL, "the killed run is complete, and its file is gone");
}

/** {@inheritdoc} */
size_t run_stop_unit_tests(void) {
  static double expected[LONG_COUNT];
  for (size_t part = 0; part < LONG_COUNT; part++) {
    expected[part] = calculate_part(part);
  }
  checked_files_clear();
  size_t failure_count = check_stopped_runs(expected);
  failure_count += check_killed_runs(expected);
  checked_files_clear(); // The last test's file.
  return failure_count;
}
