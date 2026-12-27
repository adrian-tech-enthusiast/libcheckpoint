/**
 * @file cut_unit_tests.h
 * @brief Tests how a run goes on with a file that was cut off by a stop, after each of its bytes.
 */

#ifndef CUT_UNIT_TESTS_H
#define CUT_UNIT_TESTS_H

/**
 * Run the tests of the files that were cut off.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed, otherwise EXIT_FAILURE.
 */
int run_cut_unit_tests(void);

#endif // CUT_UNIT_TESTS_H
