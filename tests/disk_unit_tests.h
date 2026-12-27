/**
 * @file disk_unit_tests.h
 * @brief Tests what happens when a file can't be written, cut or closed.
 */

#ifndef DISK_UNIT_TESTS_H
#define DISK_UNIT_TESTS_H

/**
 * Run the tests of the files that can't be written.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed, otherwise EXIT_FAILURE.
 */
int run_disk_unit_tests(void);

#endif // DISK_UNIT_TESTS_H
