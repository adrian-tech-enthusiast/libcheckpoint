#ifndef CHECKPOINT_UNIT_TESTS_H
#define CHECKPOINT_UNIT_TESTS_H

/**
 * Runs the tests of single calls: a new file from its first line to its end, a file that
 * is cut off after each of its bytes, every refusal with its reason, a disk that is full,
 * and files that can't be read, replaced, closed or deleted.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed, otherwise EXIT_FAILURE.
 */
int run_checkpoint_unit_tests(void);

#endif // CHECKPOINT_UNIT_TESTS_H
