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
 * @file watched_lock.c
 * @brief Watches the lock of a run: whether it is made and freed, and whether a part is written
 *   while nobody has it.
 *
 * The linker gives the library these functions in the place of those of the system and of libcsv.
 */

#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <threads.h>
#include <csv.h>
#include "watched_lock.h"

/**
 * Whether the system refuses each new lock.
 */
static atomic_bool is_every_lock_refused;

/**
 * How many locks were made and freed, and how often one was taken and given back.
 */
static atomic_size_t made_locks;
static atomic_size_t freed_locks;
static atomic_size_t taken_locks;
static atomic_size_t returned_locks;

/**
 * How often a part was written while nobody had the lock.
 */
static atomic_size_t open_writes;

/** {@inheritdoc} */
void watched_lock_start(bool is_refused) {
  atomic_store(&made_locks, 0);
  atomic_store(&freed_locks, 0);
  atomic_store(&taken_locks, 0);
  atomic_store(&returned_locks, 0);
  atomic_store(&open_writes, 0);
  atomic_store(&is_every_lock_refused, is_refused);
}

/** {@inheritdoc} */
struct lock_report watched_lock_stop(void) {
  atomic_store(&is_every_lock_refused, false);
  struct lock_report report = {
    .made_count = atomic_load(&made_locks),
    .freed_count = atomic_load(&freed_locks),
    .taken_count = atomic_load(&taken_locks),
    .returned_count = atomic_load(&returned_locks),
    .open_write_count = atomic_load(&open_writes),
  };
  return report;
}

/**
 * Call the system's own mtx_init().
 *
 * @param mtx_t *mutex
 *   The lock.
 * @param int type
 *   Its type.
 *
 * @return int
 *   thrd_success, or thrd_error.
 */
int __real_mtx_init(mtx_t *mutex, int type);

/**
 * Make a lock and count it, unless the test wants none.
 *
 * @param mtx_t *mutex
 *   The lock.
 * @param int type
 *   Its type.
 *
 * @return int
 *   thrd_success, or thrd_error.
 */
int __wrap_mtx_init(mtx_t *mutex, int type);

/**
 * Call the system's own mtx_destroy().
 *
 * @param mtx_t *mutex
 *   The lock.
 */
void __real_mtx_destroy(mtx_t *mutex);

/**
 * Free a lock, and count it.
 *
 * @param mtx_t *mutex
 *   The lock.
 */
void __wrap_mtx_destroy(mtx_t *mutex);

/**
 * Call the system's own mtx_lock().
 *
 * @param mtx_t *mutex
 *   The lock.
 *
 * @return int
 *   thrd_success, or thrd_error.
 */
int __real_mtx_lock(mtx_t *mutex);

/**
 * Take a lock, and count it.
 *
 * @param mtx_t *mutex
 *   The lock.
 *
 * @return int
 *   thrd_success, or thrd_error.
 */
int __wrap_mtx_lock(mtx_t *mutex);

/**
 * Call the system's own mtx_unlock().
 *
 * @param mtx_t *mutex
 *   The lock.
 *
 * @return int
 *   thrd_success, or thrd_error.
 */
int __real_mtx_unlock(mtx_t *mutex);

/**
 * Give a lock back, and count it.
 *
 * @param mtx_t *mutex
 *   The lock.
 *
 * @return int
 *   thrd_success, or thrd_error.
 */
int __wrap_mtx_unlock(mtx_t *mutex);

/**
 * Call libcsv's own csv_write_record().
 *
 * @param FILE *stream
 *   The stream.
 * @param const struct csv_format *format
 *   The format, or NULL.
 * @param const char *const *fields
 *   The fields.
 * @param size_t field_count
 *   How many there are.
 * @param int *system_error_out
 *   Receives the number of the system. It may be NULL.
 *
 * @return enum csv_status
 *   The answer of libcsv.
 */
enum csv_status __real_csv_write_record(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count, int *system_error_out);

/**
 * Write a record, and look whether somebody has the lock.
 *
 * @param FILE *stream
 *   The stream.
 * @param const struct csv_format *format
 *   The format, or NULL.
 * @param const char *const *fields
 *   The fields.
 * @param size_t field_count
 *   How many there are.
 * @param int *system_error_out
 *   Receives the number of the system. It may be NULL.
 *
 * @return enum csv_status
 *   The answer of libcsv.
 */
enum csv_status __wrap_csv_write_record(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count, int *system_error_out);

/** {@inheritdoc} */
int __wrap_mtx_init(mtx_t *mutex, int type) {
  if (atomic_load(&is_every_lock_refused)) {
    return thrd_error;
  }
  atomic_fetch_add(&made_locks, 1);
  return __real_mtx_init(mutex, type);
}

/** {@inheritdoc} */
void __wrap_mtx_destroy(mtx_t *mutex) {
  atomic_fetch_add(&freed_locks, 1);
  __real_mtx_destroy(mutex);
}

/** {@inheritdoc} */
int __wrap_mtx_lock(mtx_t *mutex) {
  int status = __real_mtx_lock(mutex);
  atomic_fetch_add(&taken_locks, 1);
  return status;
}

/** {@inheritdoc} */
int __wrap_mtx_unlock(mtx_t *mutex) {
  atomic_fetch_add(&returned_locks, 1);
  return __real_mtx_unlock(mutex);
}

/** {@inheritdoc} */
enum csv_status __wrap_csv_write_record(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count, int *system_error_out) {
  // Each one is counted while its thread has the lock. So the two numbers differ by 1 here.
  if (atomic_load(&taken_locks) != atomic_load(&returned_locks) + 1) {
    atomic_fetch_add(&open_writes, 1);
  }
  return __real_csv_write_record(stream, format, fields, field_count, system_error_out);
}
