/**
 * @file memory_unit_tests.h
 * @brief Tests every function without memory.
 */

#ifndef MEMORY_UNIT_TESTS_H
#define MEMORY_UNIT_TESTS_H

#include <allocator_counter.h>

/**
 * Run the tests without memory: each request of every function fails in turn. The
 * function says so, frees what it had, and leaves the file as it was.
 *
 * @param struct allocator_counter *counter
 *   The counter, which gives the library its memory.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed, otherwise EXIT_FAILURE.
 */
int run_memory_unit_tests(struct allocator_counter *counter);

#endif // MEMORY_UNIT_TESTS_H
