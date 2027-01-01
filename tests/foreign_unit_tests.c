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
 * @file foreign_unit_tests.c
 * @brief Tests the files that a run can't go on with: those of another run, and those that no
 *   run has written.
 */

#include <stdio.h>
#include <string.h>
#include "../include/checkpoint.h"
#include "checked_files.h"
#include "foreign_unit_tests.h"
#include "test_errors.h"
#include "test_run.h"

/**
 * The beginning of the sentence for a file of another run.
 */
#define OTHER_RUN_TEXT "'" TEST_PATH "' is from another run: "

/**
 * The room for the text of a file, and for a sentence about it.
 */
#define TEXT_SIZE 1024
#define SENTENCE_SIZE 2048

/**
 * The letters of a name and of a text that a sentence still shows whole. One byte more and they
 * are cut.
 */
#define NAME_LIMIT 60
#define TEXT_LIMIT 160

/**
 * A letter of two bytes.
 */
#define LONG_LETTER "\xC3\xA9"

/**
 * A file that a run can't go on with.
 */
struct refused_file {

  /**
   * What is wrong with it, for the line that is printed.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The text of the file.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * The kind of the refusal.
   *
   * @var enum checkpoint_status status.
   */
  enum checkpoint_status status;

  /**
   * The line that is wrong, or 0 when the values are.
   *
   * @var size_t line.
   */
  size_t line;

  /**
   * The reason, as the sentence has it behind the path, without the point at its end.
   *
   * @var const char *reason.
   */
  const char *reason;
};

/**
 * Check files that are refused: the error says what is wrong, and the file stays.
 *
 * @param const struct refused_file *cases
 *   The files.
 * @param size_t case_count
 *   How many there are.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_file_table(const struct refused_file *cases, size_t case_count) {
  size_t failure_count = 0;
  for (size_t i = 0; i < case_count; i++) {
    struct taken_parts parts = {.count = 0};
    char text[SENTENCE_SIZE];
    struct expected_error expected = {cases[i].status, CHECKPOINT_STEP_CHECK, cases[i].line, 0, text};
    if (cases[i].line > 0) {
      expected.step = CHECKPOINT_STEP_GO_ON;
      (void)snprintf(text, sizeof(text), "cannot go on with '" TEST_PATH "': its line %zu %s.", cases[i].line, cases[i].reason);
    } else {
      (void)snprintf(text, sizeof(text), "'" TEST_PATH "' %s.", cases[i].reason);
    }
    struct checkpoint_error error = test_errors_spoil();
    size_t wrong_count = checked_files_write(cases[i].text);
    wrong_count += (test_run_resume_wide(&parts, &error) != NULL);
    wrong_count += !test_errors_has(&error, TEST_PATH, &expected);
    wrong_count += (strcmp(error.reason, cases[i].reason) != 0);

    // Whoever asks for no reason gets the same answer.
    wrong_count += (test_run_resume_wide(&parts, NULL) != NULL);
    failure_count += checked_files_report("checkpoint_resume()", wrong_count, cases[i].text, cases[i].name);
  }
  return failure_count;
}

/**
 * Check the files of another run.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_other_runs(void) {
  static const struct refused_file cases[] = {
    {"another seed", "seed: 8\ninput: a.txt: line 3\n", CHECKPOINT_OTHER_RUN, 0, "is from another run: its 'seed' is '8', and not '7'"},
    {"a longer seed", "seed: 77\ninput: a.txt: line 3\n", CHECKPOINT_OTHER_RUN, 0, "is from another run: its 'seed' is '77', and not '7'"},
    {"an empty seed", "seed: \ninput: a.txt: line 3\n", CHECKPOINT_OTHER_RUN, 0, "is from another run: its 'seed' is '', and not '7'"},
    {"control characters are shown as spaces", "seed: 8\x1B[2J\r\x7F\xC2\x9B\tx\ninput: a.txt: line 3\n", CHECKPOINT_OTHER_RUN, 0, "is from another run: its 'seed' is '8 [2J    x', and not '7'"},
    {"another input", "seed: 7\ninput: a.txt: line 4\n", CHECKPOINT_OTHER_RUN, 0, "is from another run: its 'input' is 'a.txt: line 4', and not 'a.txt: line 3'"},
    {"no space behind the colon", "seed:7\ninput: a.txt: line 3\n", CHECKPOINT_OTHER_RUN, 0, "is from another run: it has no value 'seed' at this place"},
    {"a longer name", "seeds: 7\ninput: a.txt: line 3\n", CHECKPOINT_OTHER_RUN, 0, "is from another run: it has no value 'seed' at this place"},
    {"the values in another order", "input: a.txt: line 3\nseed: 7\n", CHECKPOINT_OTHER_RUN, 0, "is from another run: it has no value 'seed' at this place"},
    {"one value less", "seed: 7\n0,a,1\n", CHECKPOINT_OTHER_RUN, 0, "is from another run: it has no value 'input' at this place"},
  };
  return check_file_table(cases, sizeof(cases) / sizeof(cases[0]));
}

/**
 * Check the files with a line that the run can't have written.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_wrong_lines(void) {
  static const struct refused_file cases[] = {
    {"a letter", WIDE_LINES "0,a,1\nx,a,1\n", CHECKPOINT_WRONG_FORM, 4, "doesn't begin with the number of a part"},
    {"a number below zero", WIDE_LINES "-1,a,1\n", CHECKPOINT_WRONG_FORM, 3, "doesn't begin with the number of a part"},
    {"a third value", WIDE_LINES "more: 7\n", CHECKPOINT_WRONG_FORM, 3, "doesn't begin with the number of a part"},
    {"an empty line", WIDE_LINES "\n4,a,1\n", CHECKPOINT_WRONG_FORM, 3, "doesn't begin with the number of a part"},
    {"zeros in front of the number", WIDE_LINES "4,a,1\n003,a,1\n", CHECKPOINT_WRONG_FORM, 4, "doesn't begin with the number of a part"},
    {"a number in quotes", WIDE_LINES "\"3\",a,1\n", CHECKPOINT_WRONG_FORM, 3, "doesn't begin with the number of a part"},
    {"a space behind the number", WIDE_LINES "3 ,a,1\n", CHECKPOINT_WRONG_FORM, 3, "doesn't begin with the number of a part"},
    {"a number that is too large", WIDE_LINES "99999999999999999999999,a,1\n", CHECKPOINT_WRONG_FORM, 3, "doesn't begin with the number of a part"},
    {"a part too many", WIDE_LINES "4,a,1\n5,a,1\n", CHECKPOINT_WRONG_FORM, 4, "has a part that the run doesn't have"},
    {"the same part again", WIDE_LINES "4,a,1\n0,a,1\n4,a,1\n", CHECKPOINT_WRONG_FORM, 5, "has a part for the second time"},
    {"a cell too many", WIDE_LINES "4,a,1,b\n", CHECKPOINT_WRONG_FORM, 3, "has more cells than a part of the run"},
    {"cells that the run refuses", WIDE_LINES "0,a\n4,refused,1\n", CHECKPOINT_CALLBACK_FAILED, 4, "has cells that the run can't have written"},
    {"a quote that stays open", WIDE_LINES "4,\"a,1\n", CHECKPOINT_WRONG_FORM, 3, "can't be read: the quote that opens here never closes"},
  };
  return check_file_table(cases, sizeof(cases) / sizeof(cases[0]));
}

/**
 * Fill a text with one letter.
 *
 * @param char *text
 *   Receives the text.
 * @param size_t size
 *   Its room, with the zero byte.
 * @param char letter
 *   The letter.
 */
static void fill_text(char *text, size_t size, char letter) {
  memset(text, letter, size - 1);
  text[size - 1] = '\0';
}

/**
 * Go on with a run that has one value, and with a file that has another one.
 *
 * @param struct checkpoint_value value
 *   The value of the run.
 * @param const char *file_text
 *   What the file holds.
 * @param const char *text
 *   What the sentence has to be.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t refuse_other_value(struct checkpoint_value value, const char *file_text, const char *text) {
  const struct expected_error expected = {CHECKPOINT_OTHER_RUN, CHECKPOINT_STEP_CHECK, 0, 0, text};
  struct checkpoint_error error = test_errors_spoil();
  struct checkpoint_run run = wide_run;
  run.values = &value;
  run.value_count = 1;
  size_t wrong_count = checked_files_write(file_text);
  wrong_count += (checkpoint_resume(&run, test_run_take_any, NULL, &error) != NULL);
  return wrong_count + !test_errors_has(&error, TEST_PATH, &expected);
}

/**
 * Check a value and a name that are too long for a sentence: their beginnings are shown.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_long_values(void) {
  char name[101];
  char text[301];
  fill_text(name, sizeof(name), 'n');
  fill_text(text, sizeof(text), '1');
  const struct checkpoint_value value = {name, text};
  char file_text[TEXT_SIZE];
  char expected[SENTENCE_SIZE];
  (void)snprintf(file_text, sizeof(file_text), "%s: %s2\n", name, text);
  (void)snprintf(expected, sizeof(expected), OTHER_RUN_TEXT "its '%.*s' is '%.*s', and not '%.*s'.", NAME_LIMIT, name, TEXT_LIMIT, text, TEXT_LIMIT, text);
  size_t wrong_count = refuse_other_value(value, file_text, expected);
  return checked_files_report("checkpoint_resume()", wrong_count, file_text, "a value that is too long for a sentence");
}

/**
 * Check a name and texts that have a letter of two bytes just where a sentence cuts them. The
 * sentence ends before it.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_cut_letters_of_a_value(void) {
  char name[NAME_LIMIT];
  char text[TEXT_LIMIT];
  fill_text(name, sizeof(name), 'n');
  fill_text(text, sizeof(text), '1');
  char long_name[sizeof(name) + 2];
  char long_text[sizeof(text) + 2];
  (void)snprintf(long_name, sizeof(long_name), "%s" LONG_LETTER, name);
  (void)snprintf(long_text, sizeof(long_text), "%s" LONG_LETTER, text);
  const struct checkpoint_value value = {long_name, long_text};
  char file_text[TEXT_SIZE];
  char expected[SENTENCE_SIZE];
  (void)snprintf(file_text, sizeof(file_text), "%s: %s2\n", long_name, long_text);
  (void)snprintf(expected, sizeof(expected), OTHER_RUN_TEXT "its '%s' is '%s', and not '%s'.", name, text, text);
  size_t wrong_count = refuse_other_value(value, file_text, expected);
  return checked_files_report("checkpoint_resume()", wrong_count, file_text, "a sentence cuts no letter of a value");
}

/**
 * Check a value of Latin-1, whose last letter is the first byte of a longer one in UTF-8. It
 * fits into the sentence, so it is shown whole.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_latin_value(void) {
  const struct checkpoint_value value = {"place", "caf\xE9"};
  size_t wrong_count = refuse_other_value(value, "place: th\xE9\n", OTHER_RUN_TEXT "its 'place' is 'th\xE9', and not 'caf\xE9'.");
  return checked_files_report("checkpoint_resume()", wrong_count, "place: th\xE9\n", "a value of Latin-1 is shown whole");
}

/**
 * Check a missing name that is one byte too long for a sentence.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_long_name(void) {
  char name[NAME_LIMIT + 2];
  fill_text(name, sizeof(name), 'n');
  const struct checkpoint_value value = {name, "7"};
  char expected[SENTENCE_SIZE];
  (void)snprintf(expected, sizeof(expected), OTHER_RUN_TEXT "it has no value '%.*s' at this place.", NAME_LIMIT, name);
  size_t wrong_count = refuse_other_value(value, WIDE_LINES, expected);
  return checked_files_report("checkpoint_resume()", wrong_count, WIDE_LINES, "a missing name that is too long for a sentence");
}

/**
 * Check a missing name that has a letter of two bytes just where a sentence cuts it.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_cut_letter_of_a_name(void) {
  char name[NAME_LIMIT];
  char long_name[sizeof(name) + 2];
  fill_text(name, sizeof(name), 'n');
  (void)snprintf(long_name, sizeof(long_name), "%s" LONG_LETTER, name);
  const struct checkpoint_value value = {long_name, "7"};
  char expected[SENTENCE_SIZE];
  (void)snprintf(expected, sizeof(expected), OTHER_RUN_TEXT "it has no value '%s' at this place.", name);
  size_t wrong_count = refuse_other_value(value, WIDE_LINES, expected);
  return checked_files_report("checkpoint_resume()", wrong_count, WIDE_LINES, "a sentence cuts no letter of a name");
}

/**
 * Check a file whose value is only the beginning of the run's one. With that taken for the same,
 * a run would go on with the parts of another seed.
 *
 * @return size_t
 *   The number of failed checks.
 */
static size_t check_shorter_value(void) {
  static const char text[] = "seed: 7\n0,a,1\n";
  const struct checkpoint_value value = {"seed", "77"};
  size_t wrong_count = refuse_other_value(value, text, OTHER_RUN_TEXT "its 'seed' is '7', and not '77'.");
  return checked_files_report("checkpoint_resume()", wrong_count, text, "a shorter seed that is the beginning of the run's");
}

/** {@inheritdoc} */
size_t run_foreign_unit_tests(void) {
  size_t failure_count = check_other_runs();
  failure_count += check_wrong_lines();
  failure_count += check_shorter_value();
  failure_count += check_long_values();
  failure_count += check_cut_letters_of_a_value();
  failure_count += check_cut_letter_of_a_name();
  failure_count += check_long_name();
  failure_count += check_latin_value();
  checked_files_clear(); // The last test's file.
  return failure_count;
}
