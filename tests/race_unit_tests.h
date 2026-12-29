/**
 * @file race_unit_tests.h
 * @brief Tests what another program does in the middle of a call.
 */

#ifndef RACE_UNIT_TESTS_H
#define RACE_UNIT_TESTS_H

/**
 * Run the tests of the programs that come between two steps of a call.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed; otherwise EXIT_FAILURE.
 */
int run_race_unit_tests(void);

#endif // RACE_UNIT_TESTS_H
