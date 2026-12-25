/**
 * @file checkpoint_unit_tests.c
 * @brief Tests the single calls of the library, and the file that they leave.
 */

/**
 * For the functions for descriptors, folders and links, which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "checkpoint_unit_tests.h"
#include "kept_messages.h"
#include "test_files.h"

/**
 * How many parts the tests' run has, the most cells of one, and the lines at the top of
 * its file.
 */
#define PART_COUNT 5
#define CELL_LIMIT 2
#define FIRST_LINES "seed: 7\ninput: a.txt: line 3\n"

/**
 * Three parts of the run, in the order in which they finished. A cell with a comma is
 * quoted.
 */
#define THREE_PARTS "3,d=1,-0.5\n0,\"a, b\",0.25\n4,c,1e-300\n"

/**
 * The room for the cells of a part as the tests keep them, for the text of a file, and for
 * the messages about it.
 */
#define CELLS_SIZE 64
#define TEXT_SIZE 1024
#define MESSAGES_SIZE 2048

/**
 * More descriptors than the tests have open. The first three are the standard streams.
 */
#define DESCRIPTOR_LIMIT 256

/**
 * What every message of the library begins with: the number of LOGGER_ERROR, and the
 * source.
 */
#define MESSAGE_START "3 checkpoint "

/**
 * What the tests' run depends on.
 */
static const struct checkpoint_value test_values[] = {{"seed", "7"}, {"input", "a.txt: line 3"}};

/**
 * The tests' run.
 */
static const struct checkpoint_run test_run = {.path = TEST_PATH, .values = test_values, .value_count = 2, .part_count = PART_COUNT, .max_cell_count = CELL_LIMIT};

/**
 * A text that is longer than the buffer of a stream. run_checkpoint_unit_tests() fills it.
 */
static char long_cell[40001];

/**
 * What came from a file.
 */
struct taken_parts {

  /**
   * The cells of each part, with a '|' behind each.
   *
   * @var char cells[PART_COUNT][CELLS_SIZE].
   */
  char cells[PART_COUNT][CELLS_SIZE];

  /**
   * How many parts came.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * The marks of checkpoint_resume().
   *
   * @var int is_finished[PART_COUNT].
   */
  int is_finished[PART_COUNT];
};

/**
 * Keep the cells of a part: a checkpoint_taker. It refuses a first cell "refused".
 *
 * @param size_t part
 *   The part.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 * @param void *context
 *   The struct taken_parts.
 *
 * @return int
 *   0 when the part was taken; otherwise 1.
 */
static int take_part(size_t part, const char *const *cells, size_t cell_count, void *context) {
  struct taken_parts *parts = context;
  if ((cell_count > 0) && (strcmp(cells[0], "refused") == 0)) {
    return 1;
  }
  char *text = parts->cells[part];
  size_t length = 0;
  text[0] = '\0';
  for (size_t i = 0; i < cell_count; i++) {
    length += (size_t)snprintf(&text[length], CELLS_SIZE - length, "%s|", cells[i]);
  }
  parts->count++;
  return 0;
}

/**
 * Check a file from its first line to its end: the parts stand in the order in which they
 * came, and the file goes with a complete run.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_new_file(void) {
  static const char *const cells[][CELL_LIMIT] = {{"d=1", "-0.5"}, {"a, b", "0.25"}, {"c", "1e-300"}};
  static const size_t parts[] = {3, 0, 4};
  int failures = 0;
  for (int is_complete = 0; is_complete <= 1; is_complete++) {
    struct checkpoint *checkpoint = checkpoint_create(&test_run);
    failures += test_files_report("checkpoint_create()", checkpoint == NULL, FIRST_LINES, "the first lines are there at once");
    int add_status = 0;
    for (size_t i = 0; i < 3; i++) {
      add_status += checkpoint_add(checkpoint, parts[i], cells[i], CELL_LIMIT);
    }
    failures += test_files_report("checkpoint_add()", add_status, FIRST_LINES THREE_PARTS, "each part is in the file before it is closed");
    int close_status = checkpoint_close(checkpoint, is_complete);
    const char *expected = (is_complete == 0) ? FIRST_LINES THREE_PARTS : NULL;
    failures += test_files_report("checkpoint_close()", close_status, expected, (is_complete == 0) ? "the file of a run that isn't complete stays" : "the file of a complete run goes");
  }

  // A file without a part stays too: the caller asks how many it has.
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  int close_status = checkpoint_close(checkpoint, 0);
  failures += test_files_report("checkpoint_close()", close_status, FIRST_LINES, "the file of a run without a finished part stays");
  close_status = checkpoint_close(NULL, 1);
  return failures + unit_test_report("checkpoint_close()", close_status == 0, "no file");
}

/**
 * Check what a cell can hold: it comes back as it was, and the file has it as RFC 4180
 * asks.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_cells(void) {
  static const char *const cells[][CELL_LIMIT] = {{"a \"b\"", ",;"}, {"", " "}, {"\r", "\xC3\xA9"}, {"0x1.8p+1", ""}};
  static const char *const kept_cells[] = {"a \"b\"|,;|", "| |", "\r|\xC3\xA9|", "0x1.8p+1|", ""};
  static const size_t counts[] = {2, 2, 2, 1, 0};
  static const char expected[] = FIRST_LINES "0,\"a \"\"b\"\"\",\",;\"\n1,, \n2,\"\r\",\xC3\xA9\n3,0x1.8p+1\n4\n";
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  int status = 0;
  for (size_t i = 0; i < PART_COUNT; i++) {
    status += checkpoint_add(checkpoint, i, (counts[i] == 0) ? NULL : cells[i], counts[i]);
  }
  status += checkpoint_close(checkpoint, 0);
  int failures = test_files_report("checkpoint_add()", status, expected, "quotes, commas, empty cells, a CR, another alphabet, and no cells");

  struct taken_parts parts = {.count = 0};
  checkpoint = checkpoint_resume(&test_run, take_part, &parts, parts.is_finished);
  int wrong_count = (parts.count != PART_COUNT);
  for (size_t i = 0; i < PART_COUNT; i++) {
    wrong_count += (strcmp(parts.cells[i], kept_cells[i]) != 0);
    wrong_count += (parts.is_finished[i] != 1);
  }
  wrong_count += checkpoint_close(checkpoint, 0);
  return failures + test_files_report("checkpoint_resume()", wrong_count, expected, "each cell comes back as it was");
}

/**
 * Check a cell that is longer than the buffer of a stream.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_long_cell(void) {
  static const char start[] = FIRST_LINES "2,";
  static char expected[sizeof(start) + sizeof(long_cell)];
  const char *const cells[] = {long_cell};
  memcpy(expected, start, sizeof(start) - 1);
  memcpy(&expected[sizeof(start) - 1], long_cell, sizeof(long_cell) - 1);
  expected[sizeof(start) + sizeof(long_cell) - 2] = '\n'; // The zero behind it is there already.
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  int status = checkpoint_add(checkpoint, 2, cells, 1);
  int is_right = test_files_are(expected);
  status += checkpoint_close(checkpoint, 1);
  return unit_test_report("checkpoint_add()", (status == 0) && (is_right != 0), "a cell of 40,000 characters");
}

/**
 * A run that is refused.
 */
struct refused_run {

  /**
   * The run.
   *
   * @var struct checkpoint_run run.
   */
  struct checkpoint_run run;

  /**
   * The message, without its start and its line end.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * Check the runs that no function takes. The file that is there stays.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_refused_runs(void) {
  static const struct checkpoint_value wrong_values[][1] = {
    {{NULL, "7"}}, {{"seed", NULL}}, {{"", "7"}}, {{"7", "7"}}, {{"a:b", "7"}}, {{"a\nb", "7"}}, {{"seed", "7\n8"}}
  };
  static const char no_value[] = "the run has no value that tells it from another one.";
  static const char no_text[] = "a value of the run has no name or no text.";
  static const char wrong_name[] = "the name of a value is empty or begins with a digit.";
  static const char line_break[] = "a value has a line break, or a colon in its name.";
  const struct refused_run cases[] = {
    {{NULL, test_values, 2, PART_COUNT, CELL_LIMIT}, "there is no run, or it has no path."},
    {{TEST_PATH, NULL, 2, PART_COUNT, CELL_LIMIT}, no_value},
    {{TEST_PATH, test_values, 0, PART_COUNT, CELL_LIMIT}, no_value},
    {{TEST_PATH, test_values, 2, 0, CELL_LIMIT}, "the run has no parts."},
    {{TEST_PATH, test_values, 2, PART_COUNT, SIZE_MAX}, "a part has more cells than fit into the memory."},
    {{TEST_PATH, test_values, 2, PART_COUNT, SIZE_MAX - 1}, "the memory is missing."},
    {{TEST_PATH, wrong_values[0], 1, PART_COUNT, CELL_LIMIT}, no_text},
    {{TEST_PATH, wrong_values[1], 1, PART_COUNT, CELL_LIMIT}, no_text},
    {{TEST_PATH, wrong_values[2], 1, PART_COUNT, CELL_LIMIT}, wrong_name},
    {{TEST_PATH, wrong_values[3], 1, PART_COUNT, CELL_LIMIT}, wrong_name},
    {{TEST_PATH, wrong_values[4], 1, PART_COUNT, CELL_LIMIT}, line_break},
    {{TEST_PATH, wrong_values[5], 1, PART_COUNT, CELL_LIMIT}, line_break},
    {{TEST_PATH, wrong_values[6], 1, PART_COUNT, CELL_LIMIT}, line_break},
  };
  int failures = 0;
  for (size_t i = 0; i < (sizeof(cases) / sizeof(cases[0])); i++) {
    struct taken_parts parts = {.count = 0};
    char expected[MESSAGES_SIZE];
    (void)snprintf(expected, sizeof(expected), MESSAGE_START "%s\n" MESSAGE_START "%s\n", cases[i].expected, cases[i].expected);
    int wrong_count = test_files_write(FIRST_LINES THREE_PARTS);
    wrong_count += kept_messages_start();
    wrong_count += (checkpoint_create(&cases[i].run) != NULL);
    wrong_count += (checkpoint_resume(&cases[i].run, take_part, &parts, parts.is_finished) != NULL);
    wrong_count += (kept_messages_are(expected) == 0);
    failures += test_files_report("checkpoint_create() and checkpoint_resume()", wrong_count, FIRST_LINES THREE_PARTS, cases[i].expected);
  }
  return failures;
}

/**
 * Check the calls without a thing that they need.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_missing_arguments(void) {
  static const char resume_message[] = "checkpoint_resume() needs a function and a place for the parts.\n";
  static const char count_message[] = "checkpoint_count() needs a path and a place for its answer.\n";
  int marks[PART_COUNT] = {0};
  size_t count = 0;
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), "%s%s%s%s%s%s%s%s%s%s%s%s", MESSAGE_START, resume_message, MESSAGE_START, resume_message, MESSAGE_START, count_message, MESSAGE_START, count_message, MESSAGE_START "checkpoint_add() needs an open file.\n", MESSAGE_START, "there is no run, or it has no path.\n", MESSAGE_START "there is no run, or it has no path.\n");
  int keep_status = kept_messages_start();
  int wrong_count = (checkpoint_resume(&test_run, NULL, NULL, marks) != NULL);
  wrong_count += (checkpoint_resume(&test_run, take_part, NULL, NULL) != NULL);
  wrong_count += (checkpoint_count(NULL, &count) != CHECKPOINT_FAILURE);
  wrong_count += (checkpoint_count(TEST_PATH, NULL) != CHECKPOINT_FAILURE);
  wrong_count += (checkpoint_add(NULL, 0, NULL, 0) != 1);
  wrong_count += (checkpoint_create(NULL) != NULL);
  wrong_count += (checkpoint_resume(NULL, take_part, NULL, marks) != NULL);
  int is_right = kept_messages_are(expected);
  return unit_test_report("every function", (keep_status == 0) && (wrong_count == 0) && (is_right != 0), "a NULL where something is needed");
}

/**
 * Check the parts that are refused: the file doesn't change, and the next part is taken.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_refused_parts(void) {
  static const char *const cells[] = {"1", "2", "3"};
  static const char *const missing_cell[] = {"1", NULL};
  static const char *const broken_cell[] = {"1\n2"};
  static const char *const reasons[] = {
    "the run doesn't have the part that was added",
    "a part was added for the second time",
    "a part has more cells than the run allows",
    "a part has no cells, but a number of them",
    "a cell of a part is missing",
    "a cell of a part has a line break",
  };
  char expected[MESSAGES_SIZE];
  size_t length = 0;
  for (size_t i = 0; i < (sizeof(reasons) / sizeof(reasons[0])); i++) {
    length += (size_t)snprintf(&expected[length], sizeof(expected) - length, MESSAGE_START "%s.\n", reasons[i]);
  }
  int wrong_count = test_files_write(FIRST_LINES "3,1\n");
  struct taken_parts parts = {.count = 0};
  struct checkpoint *checkpoint = checkpoint_resume(&test_run, take_part, &parts, parts.is_finished);
  wrong_count += kept_messages_start();
  int refused_count = checkpoint_add(checkpoint, PART_COUNT, cells, 1);
  refused_count += checkpoint_add(checkpoint, 3, cells, 1);
  refused_count += checkpoint_add(checkpoint, 1, cells, CELL_LIMIT + 1);
  refused_count += checkpoint_add(checkpoint, 1, NULL, 1);
  refused_count += checkpoint_add(checkpoint, 1, missing_cell, 2);
  refused_count += checkpoint_add(checkpoint, 1, broken_cell, 1);
  wrong_count += (refused_count != 6);
  wrong_count += (kept_messages_are(expected) == 0);
  int failures = test_files_report("checkpoint_add()", wrong_count, FIRST_LINES "3,1\n", "six parts that are refused");

  // A part that was added by this program counts as written too.
  wrong_count = checkpoint_add(checkpoint, 1, cells, CELL_LIMIT);
  wrong_count += (checkpoint_add(checkpoint, 1, cells, CELL_LIMIT) != 1);
  wrong_count += checkpoint_close(checkpoint, 0);
  return failures + test_files_report("checkpoint_add()", wrong_count, FIRST_LINES "3,1\n1,1,2\n", "a part after a refused one, but only once");
}

/**
 * Check a file that was cut off inside its first lines: it is refused, and stays.
 *
 * @param const char *cut
 *   The text of the file.
 *
 * @return int
 *   0 when it is right; otherwise 1.
 */
static int check_cut_first_lines(const char *cut) {
  const char *missing_name = (strchr(cut, '\n') == NULL) ? "seed" : "input";
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), MESSAGE_START "'" TEST_PATH "' is from another run: it has no value '%s' at this place.\n", missing_name);
  struct taken_parts parts = {.count = 0};
  int wrong_count = test_files_write(cut);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_resume(&test_run, take_part, &parts, parts.is_finished) != NULL);
  wrong_count += (kept_messages_are(expected) == 0);
  wrong_count += (test_files_are(cut) == 0);
  return (wrong_count == 0) ? 0 : 1;
}

/**
 * Check a file that was cut off behind its first lines: the run goes on with the parts
 * whose line end is there, and a new part stands behind them.
 *
 * @param const char *cut
 *   The text of the file.
 *
 * @return int
 *   0 when it is right; otherwise 1.
 */
static int check_cut_parts(const char *cut) {
  static const size_t numbers[] = {3, 0, 4};
  static const char *const kept_cells[] = {"d=1|-0.5|", "a, b|0.25|", "c|1e-300|"};
  static const char *const new_cells[] = {"e", "2"};
  int wrong_count = test_files_write(cut);
  size_t counted = 99;
  wrong_count += (checkpoint_count(TEST_PATH, &counted) != CHECKPOINT_STOPPED);
  struct taken_parts parts = {.count = 0};
  struct checkpoint *checkpoint = checkpoint_resume(&test_run, take_part, &parts, parts.is_finished);

  // The parts that are complete come in their order, and no other one is marked.
  const char *line = &cut[strlen(FIRST_LINES)];
  int expected_marks[PART_COUNT] = {0};
  size_t part_count = 0;
  for (const char *line_end = strchr(line, '\n'); line_end != NULL; line_end = strchr(line, '\n')) {
    size_t part = numbers[part_count];
    expected_marks[part] = 1;
    wrong_count += (strcmp(parts.cells[part], kept_cells[part_count]) != 0);
    part_count++;
    line = &line_end[1];
  }
  wrong_count += (memcmp(parts.is_finished, expected_marks, sizeof(expected_marks)) != 0);
  wrong_count += (parts.count != part_count) || (counted != part_count);
  static const char new_line[] = "2,e,2\n";
  char expected[TEXT_SIZE];
  size_t complete_length = (size_t)(line - cut);
  memcpy(expected, cut, complete_length);
  memcpy(&expected[complete_length], new_line, sizeof(new_line));
  wrong_count += checkpoint_add(checkpoint, 2, new_cells, CELL_LIMIT);
  wrong_count += (test_files_are(expected) == 0);
  wrong_count += checkpoint_close(checkpoint, 0);
  return (wrong_count == 0) ? 0 : 1;
}

/**
 * Check a file that was cut off after each of its bytes, also where a cut number can still
 * be read.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_cut_files(void) {
  static const char whole[] = FIRST_LINES THREE_PARTS;
  size_t first_length = strlen(FIRST_LINES);
  int wrong_count = 0;
  for (size_t length = 0; length < sizeof(whole); length++) {
    char cut[sizeof(whole)];
    (void)snprintf(cut, sizeof(cut), "%.*s", (int)length, whole);
    int is_wrong = (length < first_length) ? check_cut_first_lines(cut) : check_cut_parts(cut);
    if (is_wrong != 0) {
      printf("The file that is cut after %zu bytes is wrong.\n", length);
      wrong_count++;
    }
  }
  return unit_test_report("checkpoint_resume()", wrong_count == 0, "a file that is cut after each of its bytes");
}

/**
 * A file that a run can't go on with.
 */
struct refused_file {

  /**
   * The text of the file.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * The end of the message.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * Check a table of files that are refused: the message says what is wrong, no part is
 * marked, and the file stays.
 *
 * @param const char *start
 *   What each message has before the end in the table.
 * @param const struct refused_file *cases
 *   The files.
 * @param size_t case_count
 *   How many there are.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_file_table(const char *start, const struct refused_file *cases, size_t case_count) {
  int failures = 0;
  for (size_t i = 0; i < case_count; i++) {
    static const int no_marks[PART_COUNT] = {0};
    struct taken_parts parts = {.is_finished = {5, 5, 5, 5, 5}};
    char expected[MESSAGES_SIZE];
    (void)snprintf(expected, sizeof(expected), "%s%s.\n", start, cases[i].expected);
    int wrong_count = test_files_write(cases[i].text);
    wrong_count += kept_messages_start();
    wrong_count += (checkpoint_resume(&test_run, take_part, &parts, parts.is_finished) != NULL);
    wrong_count += (kept_messages_are(expected) == 0);
    wrong_count += (memcmp(parts.is_finished, no_marks, sizeof(no_marks)) != 0);
    failures += test_files_report("checkpoint_resume()", wrong_count, cases[i].text, cases[i].expected);
  }
  return failures;
}

/**
 * Check the files of another run, and those that no run has written.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_refused_files(void) {
  static const struct refused_file other_runs[] = {
    {"seed: 8\ninput: a.txt: line 3\n", "its 'seed' is '8', and not '7'"},
    {"seed: 77\ninput: a.txt: line 3\n", "its 'seed' is '77', and not '7'"},
    {"seed: \ninput: a.txt: line 3\n", "its 'seed' is '', and not '7'"},
    {"seed: 7\ninput: a.txt: line 4\n", "its 'input' is 'a.txt: line 4', and not 'a.txt: line 3'"},
    {"seed:7\ninput: a.txt: line 3\n", "it has no value 'seed' at this place"},
    {"seeds: 7\ninput: a.txt: line 3\n", "it has no value 'seed' at this place"},
    {"input: a.txt: line 3\nseed: 7\n", "it has no value 'seed' at this place"},
    {"seed: 7\n0,a,1\n", "it has no value 'input' at this place"},
  };
  static const struct refused_file wrong_lines[] = {
    {FIRST_LINES "0,a,1\nx,a,1\n", "4 doesn't begin with the number of a part"},
    {FIRST_LINES "-1,a,1\n", "3 doesn't begin with the number of a part"},
    {FIRST_LINES "more: 7\n", "3 doesn't begin with the number of a part"},
    {FIRST_LINES "\n4,a,1\n", "3 doesn't begin with the number of a part"},
    {FIRST_LINES "4,a,1\n5,a,1\n", "4 has a part that the run doesn't have"},
    {FIRST_LINES "4,a,1\n0,a,1\n4,a,1\n", "5 has a part for the second time"},
    {FIRST_LINES "4,a,1,b\n", "3 has more cells than a part of the run"},
    {FIRST_LINES "0,a\n4,refused,1\n", "4 has cells that the run can't have written"},
    {FIRST_LINES "4,\"a,1\n", "3 isn't one of comma-separated values, or the memory is missing"},
  };
  int failures = check_file_table(MESSAGE_START "'" TEST_PATH "' is from another run: ", other_runs, sizeof(other_runs) / sizeof(other_runs[0]));
  return failures + check_file_table(MESSAGE_START "cannot go on with '" TEST_PATH "': its line ", wrong_lines, sizeof(wrong_lines) / sizeof(wrong_lines[0]));
}

/**
 * Check a value and a name that are too long for a message: their beginnings are shown.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_long_values(void) {
  char name[101];
  char text[301];
  memset(name, 'n', sizeof(name) - 1);
  name[sizeof(name) - 1] = '\0';
  memset(text, '1', sizeof(text) - 1);
  text[sizeof(text) - 1] = '\0';
  const struct checkpoint_value values[] = {{name, text}};
  struct checkpoint_run run = test_run;
  run.values = values;
  run.value_count = 1;
  char file_text[TEXT_SIZE];
  (void)snprintf(file_text, sizeof(file_text), "%s: %s2\n", name, text);
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), MESSAGE_START "'" TEST_PATH "' is from another run: its '%.60s' is '%.160s', and not '%.160s'.\n", name, text, text);
  struct taken_parts parts = {.count = 0};
  int wrong_count = test_files_write(file_text);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_resume(&run, take_part, &parts, parts.is_finished) != NULL);
  wrong_count += (kept_messages_are(expected) == 0);
  return test_files_report("checkpoint_resume()", wrong_count, file_text, "a value that is too long for a message");
}

/**
 * Ask for the parts of the run's file, and try to go on with it. Both have to fail, and the
 * number and the marks stay without a part.
 *
 * @param enum checkpoint_status expected_status
 *   What checkpoint_count() has to give.
 *
 * @return int
 *   How many things were wrong.
 */
static int refuse_file(enum checkpoint_status expected_status) {
  static const int no_marks[PART_COUNT] = {0};
  struct taken_parts parts = {.is_finished = {5, 5, 5, 5, 5}};
  size_t count = 99;
  int wrong_count = (checkpoint_count(TEST_PATH, &count) != expected_status);
  wrong_count += (count != 99);
  wrong_count += (checkpoint_resume(&test_run, take_part, &parts, parts.is_finished) != NULL);
  wrong_count += (parts.count != 0);
  return wrong_count + (memcmp(parts.is_finished, no_marks, sizeof(no_marks)) != 0);
}

/**
 * Check a file with a zero byte, which would hide the parts behind it.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_zero_byte(void) {
  static const char text[] = FIRST_LINES "0,a,1\n\0001,a,1\n";
  static const char message[] = MESSAGE_START "'" TEST_PATH "' isn't the file of a run: it has a zero byte.\n";
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), "%s%s", message, message);
  FILE *stream = fopen(TEST_PATH, "wb");
  if (stream == NULL) {
    return unit_test_report("fopen()", 0, "the file of the test");
  }
  int wrong_count = (fwrite(text, 1, sizeof(text) - 1, stream) != (sizeof(text) - 1));
  wrong_count += (fclose(stream) != 0);
  wrong_count += kept_messages_start();
  wrong_count += refuse_file(CHECKPOINT_FAILURE);
  wrong_count += (kept_messages_are(expected) == 0);
  return test_files_report("checkpoint_count() and checkpoint_resume()", wrong_count, FIRST_LINES "0,a,1\n", "a zero byte");
}

/**
 * Check what counts as a part: a line that begins with a digit and is complete. Neither the
 * run nor the rest of the file matters.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_counts(void) {
  static const char text[] = "a: 1\n-1\n0,x\n9\n:5\n\n4";
  size_t count = 99;
  int wrong_count = test_files_write(text);
  wrong_count += (checkpoint_count(TEST_PATH, &count) != CHECKPOINT_STOPPED);
  wrong_count += (count != 2);
  int failures = test_files_report("checkpoint_count()", wrong_count, text, "two complete lines that begin with a digit");
  wrong_count = test_files_write("");
  wrong_count += (checkpoint_count(TEST_PATH, &count) != CHECKPOINT_STOPPED);
  wrong_count += (count != 0);
  return failures + test_files_report("checkpoint_count()", wrong_count, "", "an empty file");
}

/**
 * Check what can't be read: no file at all, and a folder in its place. A new file can't
 * take the place of the folder either, and nothing is left of it.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_unreadable_files(void) {
  int wrong_count = test_files_prepare();
  wrong_count += kept_messages_start();
  wrong_count += refuse_file(CHECKPOINT_NONE);
  wrong_count += (kept_messages_are(MESSAGE_START "cannot read '" TEST_PATH "': No such file or directory.\n") == 0);
  int failures = test_files_report("checkpoint_count() and checkpoint_resume()", wrong_count, NULL, "no file");

  static const char read_message[] = MESSAGE_START "cannot read '" TEST_PATH "': Is a directory.\n";
  static const char write_message[] = MESSAGE_START "cannot write '" TEST_PATH "': Is a directory.\n";
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), "%s%s%s", read_message, read_message, write_message);
  wrong_count = mkdir(TEST_PATH, 0777);
  wrong_count += kept_messages_start();
  wrong_count += refuse_file(CHECKPOINT_FAILURE);
  wrong_count += (checkpoint_create(&test_run) != NULL);
  wrong_count += (kept_messages_are(expected) == 0);
  wrong_count += (rmdir(TEST_PATH) != 0);
  return failures + test_files_report("three functions", wrong_count, NULL, "a folder in the place of the file, and nothing is left");
}

/**
 * Check a file that can't be started: in a folder that isn't there, and on a full disk. The
 * file of the run that was stopped stays.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_failed_starts(void) {
  struct checkpoint_run lost_run = test_run;
  lost_run.path = "build/no-such-folder/run.txt";
  int wrong_count = kept_messages_start();
  wrong_count += (checkpoint_create(&lost_run) != NULL);
  wrong_count += (kept_messages_are(MESSAGE_START "cannot write 'build/no-such-folder/run.txt.new': No such file or directory.\n") == 0);
  int failures = unit_test_report("checkpoint_create()", wrong_count == 0, "a folder that isn't there");

  // /dev/full takes no text.
  static const char full_disk[] = MESSAGE_START "cannot write '" TEST_NEW_PATH "': No space left on device.\n";
  wrong_count = test_files_write(FIRST_LINES THREE_PARTS);
  wrong_count += (symlink("/dev/full", TEST_NEW_PATH) != 0);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_create(&test_run) != NULL);
  wrong_count += (kept_messages_are(full_disk) == 0);
  failures += test_files_report("checkpoint_create()", wrong_count, FIRST_LINES THREE_PARTS, "a full disk leaves the earlier file");

  // With a long value, the disk is full before the last line is written.
  const struct checkpoint_value long_values[] = {{"text", long_cell}};
  struct checkpoint_run long_run = test_run;
  long_run.values = long_values;
  long_run.value_count = 1;
  wrong_count = (symlink("/dev/full", TEST_NEW_PATH) != 0);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_create(&long_run) != NULL);
  wrong_count += (kept_messages_are(full_disk) == 0);
  failures += test_files_report("checkpoint_create()", wrong_count, FIRST_LINES THREE_PARTS, "a full disk in the middle of a value");

  static const int no_marks[PART_COUNT] = {0};
  struct taken_parts parts = {.count = 0};
  wrong_count = (symlink("/dev/full", TEST_NEW_PATH) != 0);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_resume(&test_run, take_part, &parts, parts.is_finished) != NULL);
  wrong_count += (kept_messages_are(full_disk) == 0);
  wrong_count += (memcmp(parts.is_finished, no_marks, sizeof(no_marks)) != 0);
  return failures + test_files_report("checkpoint_resume()", wrong_count, FIRST_LINES THREE_PARTS, "a full disk leaves the file, and marks no part");
}

/**
 * Find the descriptor of a file that this program has open.
 *
 * @param const char *path
 *   The path of the file.
 *
 * @return int
 *   The descriptor, or -1 when the file isn't open.
 */
static int find_descriptor(const char *path) {
  struct stat wanted;
  int wanted_status = stat(path, &wanted);
  for (int descriptor = STDERR_FILENO + 1; (descriptor < DESCRIPTOR_LIMIT) && (wanted_status == 0); descriptor++) {
    struct stat found;
    int status = fstat(descriptor, &found);
    if ((status == 0) && (found.st_ino == wanted.st_ino) && (found.st_dev == wanted.st_dev)) {
      return descriptor;
    }
  }
  return -1;
}

/**
 * Fill the disk for one open file: its descriptor leads to /dev/full from here on.
 *
 * @param int descriptor
 *   The descriptor.
 *
 * @return int
 *   Another descriptor of the file, for empty_disk(); -1 when it didn't work.
 */
static int fill_disk(int descriptor) {
  int full_descriptor = open("/dev/full", O_WRONLY);
  if (full_descriptor < 0) {
    return -1;
  }
  int kept_descriptor = dup(descriptor);
  if (kept_descriptor >= 0) {
    (void)dup2(full_descriptor, descriptor); // The test notices when it didn't work.
  }
  (void)close(full_descriptor);
  return kept_descriptor;
}

/**
 * Give the disk room again.
 *
 * @param int descriptor
 *   The descriptor of the open file.
 * @param int kept_descriptor
 *   What fill_disk() gave. It is closed.
 */
static void empty_disk(int descriptor, int kept_descriptor) {
  (void)dup2(kept_descriptor, descriptor); // As above.
  (void)close(kept_descriptor);
}

/**
 * Check a disk that becomes full between two parts. The reason is logged once, and no later
 * part is written, also when there is room again: it could stand behind a piece of a line.
 *
 * @param const char *second_cell
 *   A cell of the part that the disk has no room for.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_disk_that_fills(const char *second_cell) {
  static const char *const cells[] = {"a", "1"};
  const char *const full_cells[] = {"a", second_cell};
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  int wrong_count = checkpoint_add(checkpoint, 1, cells, CELL_LIMIT);
  int descriptor = find_descriptor(TEST_PATH);
  int kept_descriptor = (descriptor < 0) ? -1 : fill_disk(descriptor);
  if (kept_descriptor < 0) {
    (void)checkpoint_close(checkpoint, 0); // The test has failed already.
    return unit_test_report("dup()", 0, "the full disk of the test");
  }
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_add(checkpoint, 2, full_cells, CELL_LIMIT) != 1);
  empty_disk(descriptor, kept_descriptor);
  wrong_count += (checkpoint_add(checkpoint, 3, cells, CELL_LIMIT) != 1);
  wrong_count += checkpoint_close(checkpoint, 0);
  wrong_count += (kept_messages_are(MESSAGE_START "cannot write '" TEST_PATH "': No space left on device.\n") == 0);
  return test_files_report("checkpoint_add()", wrong_count, FIRST_LINES "1,a,1\n", "a disk that fills: one message, no part after it, and the ones from before stay");
}

/**
 * Check a file that can't be closed, and one that can't be deleted.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_failed_closes(void) {
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  int descriptor = find_descriptor(TEST_PATH);
  int wrong_count = (close(descriptor) != 0);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_close(checkpoint, 0) != 1);
  wrong_count += (kept_messages_are(MESSAGE_START "cannot write '" TEST_PATH "': Bad file descriptor.\n") == 0);
  int failures = test_files_report("checkpoint_close()", wrong_count, FIRST_LINES, "a file that can't be closed");

  checkpoint = checkpoint_create(&test_run);
  wrong_count = (unlink(TEST_PATH) != 0);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_close(checkpoint, 1) != 1);
  wrong_count += (kept_messages_are(MESSAGE_START "cannot delete '" TEST_PATH "': No such file or directory.\n") == 0);
  return failures + test_files_report("checkpoint_close()", wrong_count, NULL, "a file that can't be deleted");
}

/** {@inheritdoc} */
int run_checkpoint_unit_tests(void) {
  memset(long_cell, 'x', sizeof(long_cell) - 1);
  int prepare_status = test_files_prepare();
  int failures = unit_test_report("mkdir()", prepare_status == 0, "the folder of the tests");
  failures += check_new_file();
  failures += check_cells();
  failures += check_long_cell();
  failures += check_refused_runs();
  failures += check_missing_arguments();
  failures += check_refused_parts();
  failures += check_cut_files();
  failures += check_refused_files();
  failures += check_long_values();
  failures += check_zero_byte();
  failures += check_counts();
  failures += check_unreadable_files();
  failures += check_failed_starts();
  failures += check_disk_that_fills("1");
  failures += check_disk_that_fills(long_cell);
  failures += check_failed_closes();
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
