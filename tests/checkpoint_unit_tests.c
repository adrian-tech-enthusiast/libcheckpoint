/**
 * @file checkpoint_unit_tests.c
 * @brief Tests the single calls of the library, and the file that they leave.
 */

/**
 * For the functions for descriptors, folders and links, which C11 doesn't have.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <filehelper.h>
#include <test.h>
#include "../include/checkpoint.h"
#include "checkpoint_unit_tests.h"
#include "kept_messages.h"
#include "planned_calls.h"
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
 * What every message of the library begins with: its level and the source.
 */
#define MESSAGE_START "ERROR checkpoint: "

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
  if (cell_count > 0 && strcmp(cells[0], "refused") == 0) {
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
 * Start a run, add three parts, and close it.
 *
 * @return int
 *   The number of failures.
 */
static int check_new_file(void) {
  static const char *const cells[][CELL_LIMIT] = {{"d=1", "-0.5"}, {"a, b", "0.25"}, {"c", "1e-300"}};
  static const size_t parts[] = {3, 0, 4};
  int wrong_count = test_files_prepare();
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  wrong_count += checkpoint == NULL;
  int failures = test_files_report("checkpoint_create()", wrong_count, FIRST_LINES, "the first lines are there at once");
  int add_status = 0;
  for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
    add_status += checkpoint_add(checkpoint, parts[i], cells[i], CELL_LIMIT);
  }
  failures += test_files_report("checkpoint_add()", add_status, FIRST_LINES THREE_PARTS, "each part is in the file before it is closed");
  int close_status = checkpoint_close(checkpoint);
  failures += test_files_report("checkpoint_close()", close_status, FIRST_LINES THREE_PARTS, "the file of a run that isn't complete stays");
  close_status = checkpoint_close(NULL);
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
  int status = test_files_prepare();
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  for (size_t i = 0; i < PART_COUNT; i++) {
    status += checkpoint_add(checkpoint, i, (counts[i] == 0) ? NULL : cells[i], counts[i]);
  }
  status += checkpoint_close(checkpoint);
  int failures = test_files_report("checkpoint_add()", status, expected, "quotes, commas, empty cells, a CR, another alphabet, and no cells");

  struct taken_parts parts = {.count = 0};
  checkpoint = checkpoint_resume(&test_run, take_part, &parts);
  int wrong_count = parts.count != PART_COUNT;
  for (size_t i = 0; i < PART_COUNT; i++) {
    wrong_count += strcmp(parts.cells[i], kept_cells[i]) != 0;
    wrong_count += !checkpoint_has_part(checkpoint, i);
  }
  wrong_count += checkpoint_close(checkpoint);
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
  int status = test_files_prepare();
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  status += checkpoint_add(checkpoint, 2, cells, 1);
  int is_right = test_files_are(expected);
  status += checkpoint_close(checkpoint);
  return unit_test_report("checkpoint_add()", status == 0 && is_right != 0, "a cell of 40,000 characters");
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
    {{NULL, "7"}}, {{"seed", NULL}}, {{"", "7"}}, {{"0a", "7"}}, {{"9a", "7"}}, {{"a:b", "7"}}, {{"a\nb", "7"}}, {{"seed", "7\n8"}}
  };
  static const struct checkpoint_value second_is_wrong[] = {{"seed", "7"}, {"input", NULL}};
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
    {{TEST_PATH, wrong_values[4], 1, PART_COUNT, CELL_LIMIT}, wrong_name},
    {{TEST_PATH, wrong_values[5], 1, PART_COUNT, CELL_LIMIT}, line_break},
    {{TEST_PATH, wrong_values[6], 1, PART_COUNT, CELL_LIMIT}, line_break},
    {{TEST_PATH, wrong_values[7], 1, PART_COUNT, CELL_LIMIT}, line_break},
    {{TEST_PATH, second_is_wrong, 2, PART_COUNT, CELL_LIMIT}, no_text},
  };
  int failures = 0;
  for (size_t i = 0; i < (sizeof(cases) / sizeof(cases[0])); i++) {
    struct taken_parts parts = {.count = 0};
    char expected[MESSAGES_SIZE];
    (void)snprintf(expected, sizeof(expected), MESSAGE_START "%s\n" MESSAGE_START "%s\n" MESSAGE_START "%s\n", cases[i].expected, cases[i].expected, cases[i].expected);
    int wrong_count = test_files_write(FIRST_LINES THREE_PARTS);
    wrong_count += kept_messages_start();
    wrong_count += checkpoint_create(&cases[i].run) != NULL;
    wrong_count += checkpoint_overwrite(&cases[i].run) != NULL;
    wrong_count += checkpoint_resume(&cases[i].run, take_part, &parts) != NULL;
    wrong_count += !kept_messages_are(expected);
    failures += test_files_report("three functions", wrong_count, FIRST_LINES THREE_PARTS, cases[i].expected);
  }
  return failures;
}

/**
 * Write the messages that a check expects, one behind the other.
 *
 * @param char expected[MESSAGES_SIZE]
 *   Receives them.
 * @param const char *const *reasons
 *   The reasons, without a full stop. Together, they are shorter than the room.
 * @param size_t reason_count
 *   How many there are.
 */
static void write_messages(char expected[MESSAGES_SIZE], const char *const *reasons, size_t reason_count) {
  size_t length = 0;
  for (size_t i = 0; i < reason_count; i++) {
    int message_length = snprintf(&expected[length], MESSAGES_SIZE - length, MESSAGE_START "%s.\n", reasons[i]);
    length += (size_t)message_length;
  }
}

/**
 * Check the calls without a thing that they need.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_missing_arguments(void) {
  static const char *const reasons[] = {
    "checkpoint_resume() needs a function that takes the parts",
    "checkpoint_count() needs a path and a place for its answer",
    "checkpoint_count() needs a path and a place for its answer",
    "checkpoint_add() needs an open file",
    "checkpoint_has_part() needs an open file",
    "checkpoint_finish() needs an open file",
    "there is no run, or it has no path",
    "there is no run, or it has no path",
    "there is no run, or it has no path",
  };
  char expected[MESSAGES_SIZE];
  write_messages(expected, reasons, sizeof(reasons) / sizeof(reasons[0]));
  size_t count = 99;
  int wrong_count = kept_messages_start();
  wrong_count += checkpoint_resume(&test_run, NULL, NULL) != NULL;
  wrong_count += checkpoint_count(NULL, &count) != CHECKPOINT_FAILURE || count != 0;
  wrong_count += checkpoint_count(TEST_PATH, NULL) != CHECKPOINT_FAILURE;
  wrong_count += checkpoint_add(NULL, 0, NULL, 0) != 1;
  wrong_count += checkpoint_has_part(NULL, 0);
  wrong_count += checkpoint_finish(NULL) != 1;
  wrong_count += checkpoint_create(NULL) != NULL;
  wrong_count += checkpoint_overwrite(NULL) != NULL;
  wrong_count += checkpoint_resume(NULL, take_part, NULL) != NULL;
  wrong_count += !kept_messages_are(expected);
  return unit_test_report("every function", wrong_count == 0, "a NULL where something is needed");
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
  write_messages(expected, reasons, sizeof(reasons) / sizeof(reasons[0]));
  int wrong_count = test_files_write(FIRST_LINES "3,1\n");
  struct taken_parts parts = {.count = 0};
  struct checkpoint *checkpoint = checkpoint_resume(&test_run, take_part, &parts);
  wrong_count += kept_messages_start();
  int refused_count = checkpoint_add(checkpoint, PART_COUNT, cells, 1);
  refused_count += checkpoint_add(checkpoint, 3, cells, 1);
  refused_count += checkpoint_add(checkpoint, 1, cells, CELL_LIMIT + 1);
  refused_count += checkpoint_add(checkpoint, 1, NULL, 1);
  refused_count += checkpoint_add(checkpoint, 1, missing_cell, 2);
  refused_count += checkpoint_add(checkpoint, 1, broken_cell, 1);
  wrong_count += refused_count != 6;
  wrong_count += !kept_messages_are(expected);
  int failures = test_files_report("checkpoint_add()", wrong_count, FIRST_LINES "3,1\n", "six parts that are refused");

  // A part that was added by this program is given too.
  wrong_count = checkpoint_add(checkpoint, 1, cells, CELL_LIMIT);
  wrong_count += checkpoint_add(checkpoint, 1, cells, CELL_LIMIT) != 1;
  wrong_count += checkpoint_close(checkpoint);
  return failures + test_files_report("checkpoint_add()", wrong_count, FIRST_LINES "3,1\n1,1,2\n", "a part after a refused one, but only once");
}

/**
 * A file that was cut off.
 */
struct cut_file {

  /**
   * Its bytes.
   *
   * @var char bytes[TEXT_SIZE].
   */
  char bytes[TEXT_SIZE];

  /**
   * How many there are, with the zeros at the end.
   *
   * @var size_t length.
   */
  size_t length;
};

/**
 * Check a file that was cut off inside its first lines: it is refused, and stays.
 *
 * @param const struct cut_file *cut
 *   The file.
 *
 * @return int
 *   0 when it is right; otherwise 1.
 */
static int check_cut_first_lines(const struct cut_file *cut) {
  const char *missing_name = (strchr(cut->bytes, '\n') == NULL) ? "seed" : "input";
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), MESSAGE_START "'" TEST_PATH "' is from another run: it has no value '%s' at this place.\n", missing_name);
  struct taken_parts parts = {.count = 0};
  int wrong_count = test_files_write_bytes(cut->bytes, cut->length);
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_resume(&test_run, take_part, &parts) != NULL;
  wrong_count += !kept_messages_are(expected);
  wrong_count += !test_files_are_bytes(cut->bytes, cut->length);
  return (wrong_count == 0) ? 0 : 1;
}

/**
 * Compare what came from a cut file with the lines that are complete in it.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file, which says the parts that are given.
 * @param const struct taken_parts *parts
 *   What came.
 * @param size_t line_count
 *   How many of THREE_PARTS are complete.
 * @param const char *new_cells
 *   The cells of part 2, which was added later, as take_part() keeps them; NULL when it
 *   isn't there.
 *
 * @return int
 *   0 when each complete part came, and no other one; otherwise 1.
 */
static int compare_parts(const struct checkpoint *checkpoint, const struct taken_parts *parts, size_t line_count, const char *new_cells) {
  static const size_t numbers[] = {3, 0, 4};
  static const char *const kept_cells[] = {"d=1|-0.5|", "a, b|0.25|", "c|1e-300|"};
  int expected_marks[PART_COUNT] = {0};
  int wrong_count = 0;
  for (size_t i = 0; i < line_count; i++) {
    expected_marks[numbers[i]] = 1;
    wrong_count += strcmp(parts->cells[numbers[i]], kept_cells[i]) != 0;
  }
  size_t expected_count = line_count;
  if (new_cells != NULL) {
    expected_marks[2] = 1;
    expected_count++;
    wrong_count += strcmp(parts->cells[2], new_cells) != 0;
  }
  for (size_t part = 0; part < PART_COUNT; part++) {
    wrong_count += checkpoint_has_part(checkpoint, part) != expected_marks[part];
  }
  wrong_count += parts->count != expected_count;
  return (wrong_count == 0) ? 0 : 1;
}

/**
 * Check a file that was cut off behind its first lines. The run goes on with the parts
 * whose line end is there, in the same file. The piece that was cut off is gone before a new
 * part comes, and the run can go on again.
 *
 * @param const struct cut_file *cut
 *   The file.
 * @param const char *new_cell
 *   The only cell of the new part.
 *
 * @return int
 *   0 when it is right; otherwise 1.
 */
static int check_cut_parts(const struct cut_file *cut, const char *new_cell) {
  size_t line_count = 0;
  size_t complete_length = strlen(FIRST_LINES);
  for (const char *line_end = strchr(&cut->bytes[complete_length], '\n'); line_end != NULL; line_end = strchr(&line_end[1], '\n')) {
    complete_length = (size_t)(&line_end[1] - cut->bytes);
    line_count++;
  }
  char new_line[CELLS_SIZE];
  size_t new_length = (size_t)snprintf(new_line, sizeof(new_line), "2,%s\n", new_cell);
  char kept_cell[CELLS_SIZE];
  (void)snprintf(kept_cell, sizeof(kept_cell), "%s|", new_cell);
  struct cut_file expected = *cut;
  memcpy(&expected.bytes[complete_length], new_line, new_length);
  expected.length = complete_length + new_length;

  struct stat before = {.st_ino = 0};
  struct stat after = {.st_ino = 0};
  size_t counted = 99;
  struct taken_parts parts = {.count = 0};
  int wrong_count = test_files_write_bytes(cut->bytes, cut->length);
  wrong_count += stat(TEST_PATH, &before) != 0;
  wrong_count += checkpoint_count(TEST_PATH, &counted) != CHECKPOINT_STOPPED || counted != line_count;
  struct checkpoint *checkpoint = checkpoint_resume(&test_run, take_part, &parts);
  wrong_count += compare_parts(checkpoint, &parts, line_count, NULL);
  wrong_count += !test_files_are_bytes(cut->bytes, complete_length);
  wrong_count += checkpoint_add(checkpoint, 2, &new_cell, 1);
  wrong_count += !test_files_are_bytes(expected.bytes, expected.length);
  wrong_count += checkpoint_close(checkpoint);
  wrong_count += stat(TEST_PATH, &after) != 0 || after.st_ino != before.st_ino;

  struct taken_parts next_parts = {.count = 0};
  checkpoint = checkpoint_resume(&test_run, take_part, &next_parts);
  wrong_count += compare_parts(checkpoint, &next_parts, line_count, kept_cell);
  wrong_count += checkpoint_close(checkpoint);
  wrong_count += !test_files_are_bytes(expected.bytes, expected.length);
  return (wrong_count == 0) ? 0 : 1;
}

/**
 * Check a file that was cut off after each of its bytes, also where a cut number can still
 * be read: as it is, and with the zeros behind it that a power failure can leave. The new
 * part is once shorter and once longer than every piece.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_cut_files(void) {
  static const char whole[] = FIRST_LINES THREE_PARTS;
  static const char *const new_cells[] = {"", "a cell that is longer than every piece"};
  static const size_t zero_counts[] = {0, 1, 20};
  size_t first_length = strlen(FIRST_LINES);
  int wrong_count = 0;
  for (size_t length = 0; length < sizeof(whole); length++) {
    for (size_t i = 0; i < (sizeof(zero_counts) / sizeof(zero_counts[0])); i++) {
      struct cut_file cut = {.length = length + zero_counts[i]};
      memcpy(cut.bytes, whole, length);
      int is_wrong = 0;
      if (length < first_length) {
        is_wrong = check_cut_first_lines(&cut);
      } else {
        is_wrong = check_cut_parts(&cut, new_cells[0]);
        is_wrong += check_cut_parts(&cut, new_cells[1]);
      }
      if (is_wrong != 0) {
        printf("The file that is cut after %zu bytes, with %zu zeros behind it, is wrong.\n", length, zero_counts[i]);
        wrong_count++;
      }
    }
  }
  return unit_test_report("checkpoint_resume()", wrong_count == 0, "a file that is cut after each of its bytes, with and without zeros behind it");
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
    struct taken_parts parts = {.count = 0};
    char expected[MESSAGES_SIZE];
    (void)snprintf(expected, sizeof(expected), "%s%s.\n", start, cases[i].expected);
    int wrong_count = test_files_write(cases[i].text);
    wrong_count += kept_messages_start();
    wrong_count += checkpoint_resume(&test_run, take_part, &parts) != NULL;
    wrong_count += !kept_messages_are(expected);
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
    {FIRST_LINES "4,a,1\n003,a,1\n", "4 doesn't begin with the number of a part"},
    {FIRST_LINES "\"3\",a,1\n", "3 doesn't begin with the number of a part"},
    {FIRST_LINES "3 ,a,1\n", "3 doesn't begin with the number of a part"},
    {FIRST_LINES "99999999999999999999999,a,1\n", "3 doesn't begin with the number of a part"},
    {FIRST_LINES "4,a,1\n5,a,1\n", "4 has a part that the run doesn't have"},
    {FIRST_LINES "4,a,1\n0,a,1\n4,a,1\n", "5 has a part for the second time"},
    {FIRST_LINES "4,a,1,b\n", "3 has more cells than a part of the run"},
    {FIRST_LINES "0,a\n4,refused,1\n", "4 has cells that the run can't have written"},
    {FIRST_LINES "4,\"a,1\n", "3 can't be read: the quote that opens here never closes"},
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
  wrong_count += checkpoint_resume(&run, take_part, &parts) != NULL;
  wrong_count += !kept_messages_are(expected);
  return test_files_report("checkpoint_resume()", wrong_count, file_text, "a value that is too long for a message");
}

/**
 * Go on with a run whose name and texts have a letter of two bytes just where a message cuts
 * them. The message ends before it.
 *
 * @return int
 *   The number of failures.
 */
static int check_cut_letters(void) {
  char name[60];
  char text[160];
  memset(name, 'n', sizeof(name) - 1);
  name[sizeof(name) - 1] = '\0';
  memset(text, '1', sizeof(text) - 1);
  text[sizeof(text) - 1] = '\0';
  char long_name[sizeof(name) + 2];
  char long_text[sizeof(text) + 2];
  (void)snprintf(long_name, sizeof(long_name), "%s\xC3\xA9", name);
  (void)snprintf(long_text, sizeof(long_text), "%s\xC3\xA9", text);
  const struct checkpoint_value values[] = {{long_name, long_text}};
  struct checkpoint_run run = test_run;
  run.values = values;
  run.value_count = 1;
  char file_text[TEXT_SIZE];
  (void)snprintf(file_text, sizeof(file_text), "%s: %s2\n", long_name, long_text);
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), MESSAGE_START "'" TEST_PATH "' is from another run: its '%s' is '%s', and not '%s'.\n", name, text, text);
  struct taken_parts parts = {.count = 0};
  int wrong_count = test_files_write(file_text);
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_resume(&run, take_part, &parts) != NULL;
  wrong_count += !kept_messages_are(expected);
  int failures = test_files_report("checkpoint_resume()", wrong_count, file_text, "a message cuts no letter of a value");

  (void)snprintf(expected, sizeof(expected), MESSAGE_START "'" TEST_PATH "' is from another run: it has no value '%s' at this place.\n", name);
  wrong_count = test_files_write(FIRST_LINES);
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_resume(&run, take_part, &parts) != NULL;
  wrong_count += !kept_messages_are(expected);
  return failures + test_files_report("checkpoint_resume()", wrong_count, FIRST_LINES, "a message cuts no letter of a name");
}

/**
 * Ask for the parts of the run's file, and try to go on with it. Both have to fail, and no
 * part comes.
 *
 * @param enum checkpoint_status expected_status
 *   What checkpoint_count() has to give.
 *
 * @return int
 *   How many things were wrong.
 */
static int refuse_file(enum checkpoint_status expected_status) {
  struct taken_parts parts = {.count = 0};
  size_t count = 99;
  int wrong_count = checkpoint_count(TEST_PATH, &count) != expected_status;
  wrong_count += count != 0;
  wrong_count += checkpoint_resume(&test_run, take_part, &parts) != NULL;
  return wrong_count + (parts.count != 0);
}

/**
 * Check a file with something behind a zero byte, which would hide it: no stop leaves that.
 *
 * @param const char *bytes
 *   The bytes of the file.
 * @param size_t length
 *   How many there are.
 * @param const char *name
 *   What stands behind the zero byte.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_zero_byte(const char *bytes, size_t length, const char *name) {
  static const char message[] = MESSAGE_START "'" TEST_PATH "' isn't the file of a run: it has a zero byte.\n";
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), "%s%s", message, message);
  int wrong_count = test_files_write_bytes(bytes, length);
  wrong_count += kept_messages_start();
  wrong_count += refuse_file(CHECKPOINT_FAILURE);
  wrong_count += !kept_messages_are(expected);
  wrong_count += !test_files_are_bytes(bytes, length);
  return unit_test_report("checkpoint_count() and checkpoint_resume()", wrong_count == 0, name);
}

/**
 * Check the zero bytes that no stop leaves.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_zero_bytes(void) {
  static const char part_behind[] = FIRST_LINES "0,a,1\n\0001,a,1\n";
  static const char piece_behind[] = FIRST_LINES "0,a,1\n1,\0a";
  static const char zeros_behind[] = FIRST_LINES "0,a,1\n1,\0a\0\0";
  int failures = check_zero_byte(part_behind, sizeof(part_behind) - 1, "a zero byte in front of a part");
  failures += check_zero_byte(piece_behind, sizeof(piece_behind) - 1, "a zero byte in the piece that was cut off");
  return failures + check_zero_byte(zeros_behind, sizeof(zeros_behind) - 1, "a zero byte in the piece, and zeros at the end");
}

/**
 * Check what counts as a part: a line that begins with a digit and is complete. Neither the
 * run nor the rest of the file matters.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_counts(void) {
  static const char text[] = "a: 1\n-1\n0,x\n9\n:5\n\n003,x\n\"3\",x\n00\n4 ,x\n99999999999999999999999\n4";
  size_t count = 99;
  int wrong_count = test_files_write(text);
  wrong_count += checkpoint_count(TEST_PATH, &count) != CHECKPOINT_STOPPED;
  wrong_count += count != 2;
  int failures = test_files_report("checkpoint_count()", wrong_count, text, "two complete lines that begin with the number of a part");
  wrong_count = test_files_write("");
  wrong_count += checkpoint_count(TEST_PATH, &count) != CHECKPOINT_STOPPED;
  wrong_count += count != 0;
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
  wrong_count += !kept_messages_are(MESSAGE_START "cannot open '" TEST_PATH "': No such file or directory.\n");
  int failures = test_files_report("checkpoint_count() and checkpoint_resume()", wrong_count, NULL, "no file");

  static const char open_message[] = MESSAGE_START "cannot open '" TEST_PATH "': Is a directory.\n";
  static const char draft_message[] = MESSAGE_START "cannot start the '.unfinished' file of '" TEST_PATH "': Is a directory.\n";
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), "%s%s%s", open_message, open_message, draft_message);
  wrong_count = mkdir(TEST_PATH, 0777);
  wrong_count += kept_messages_start();
  wrong_count += refuse_file(CHECKPOINT_FAILURE);
  wrong_count += checkpoint_create(&test_run) != NULL;
  wrong_count += !kept_messages_are(expected);
  wrong_count += rmdir(TEST_PATH) != 0;
  return failures + test_files_report("three functions", wrong_count, NULL, "a folder in the place of the file, and nothing is left");
}

/**
 * Let the disk be full for the unfinished file, while a run looks at the earlier one.
 *
 * @return int
 *   0 on success; otherwise 1.
 */
static int fill_disk_of_new_file(void) {
  struct full_disk disk;
  int status = test_files_fill_disk(&disk, TEST_NEW_PATH);
  // The library closes the first descriptor, and nobody needs the second one.
  return (status == 0 && close(disk.kept_descriptor) == 0) ? 0 : 1;
}

/**
 * Replace a file while the disk is full.
 *
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *name
 *   The name of the check.
 *
 * @return int
 *   The number of failures.
 */
static int check_full_disk(const struct checkpoint_run *run, const char *name) {
  int wrong_count = test_files_write(FIRST_LINES THREE_PARTS);
  planned_calls_start((struct call_plan){.lock_number = 1, .program = fill_disk_of_new_file});
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_overwrite(run) != NULL;
  wrong_count += !kept_messages_are(MESSAGE_START "cannot write '" TEST_PATH "': No space left on device.\n");
  struct call_report report = planned_calls_stop();
  wrong_count += report.lock_count != 1 || report.wrong_count != 0;
  return test_files_report("checkpoint_overwrite()", wrong_count, FIRST_LINES THREE_PARTS, name);
}

/**
 * Start runs whose file can't be written: in a folder that isn't there, and on a full disk.
 *
 * @return int
 *   The number of failures.
 */
static int check_failed_starts(void) {
  struct checkpoint_run lost_run = test_run;
  lost_run.path = "build/no-such-folder/run.txt";
  int wrong_count = kept_messages_start();
  wrong_count += checkpoint_create(&lost_run) != NULL;
  wrong_count += !kept_messages_are(MESSAGE_START "cannot start the '.unfinished' file of 'build/no-such-folder/run.txt': No such file or directory.\n");
  int failures = unit_test_report("checkpoint_create()", wrong_count == 0, "a folder that isn't there");
  failures += check_full_disk(&test_run, "a full disk leaves the earlier file");

  // With a long value, the disk is full before the last line is written.
  const struct checkpoint_value long_values[] = {{"text", long_cell}};
  struct checkpoint_run long_run = test_run;
  long_run.values = long_values;
  long_run.value_count = 1;
  return failures + check_full_disk(&long_run, "a full disk in the middle of a value");
}

/**
 * Open a file that may be read and not written. Who asks for its parts learns that at once.
 *
 * @return int
 *   The number of failures.
 */
static int check_unwritable_file(void) {
  static const char message[] = MESSAGE_START "cannot open '" TEST_PATH "': Permission denied.\n";
  static const char text[] = FIRST_LINES THREE_PARTS;
  // The administrator may write everywhere.
  uid_t user = geteuid();
  if (user == 0) {
    return unit_test_report("a file that may not be written", 1, "a check is skipped, because no file is closed for the administrator");
  }
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), "%s%s%s%s", message, message, message, message);
  int wrong_count = test_files_write(text);
  wrong_count += chmod(TEST_PATH, S_IRUSR) != 0;
  wrong_count += kept_messages_start();
  wrong_count += refuse_file(CHECKPOINT_FAILURE);
  wrong_count += checkpoint_create(&test_run) != NULL;
  wrong_count += checkpoint_overwrite(&test_run) != NULL;
  wrong_count += !kept_messages_are(expected);
  wrong_count += chmod(TEST_PATH, S_IRUSR | S_IWUSR) != 0;
  return test_files_report("four functions", wrong_count, text, "a file that may not be written");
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
  struct full_disk disk;
  int wrong_count = test_files_prepare();
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  wrong_count += checkpoint_add(checkpoint, 1, cells, CELL_LIMIT);
  wrong_count += test_files_fill_disk(&disk, TEST_PATH);
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_add(checkpoint, 2, full_cells, CELL_LIMIT) != 1;
  test_files_empty_disk(&disk);
  wrong_count += checkpoint_add(checkpoint, 3, cells, CELL_LIMIT) != 1;
  wrong_count += !checkpoint_has_part(checkpoint, 2) || !checkpoint_has_part(checkpoint, 3);
  // Whoever asks only at the end has to learn it too.
  wrong_count += checkpoint_close(checkpoint) != 1;
  wrong_count += !kept_messages_are(MESSAGE_START "cannot write '" TEST_PATH "': No space left on device.\n");
  return test_files_report("checkpoint_add()", wrong_count, FIRST_LINES "1,a,1\n", "a disk that fills: one message, no part after it, and the ones from before stay");
}

/**
 * Check a disk that is full when a run goes on: the run begins, its next part can't be
 * written, and the file has every complete line.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_full_disk_later(void) {
  static const char *const cells[] = {"a", "1"};
  static const char text[] = FIRST_LINES THREE_PARTS "1,0.0031";
  struct full_disk disk;
  struct taken_parts parts = {.count = 0};
  int wrong_count = test_files_write(text);
  struct checkpoint *checkpoint = checkpoint_resume(&test_run, take_part, &parts);
  wrong_count += test_files_fill_disk(&disk, TEST_PATH);
  wrong_count += parts.count != 3;
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_add(checkpoint, 1, cells, CELL_LIMIT) != 1;
  test_files_empty_disk(&disk);
  wrong_count += checkpoint_close(checkpoint) != 1;
  wrong_count += !kept_messages_are(MESSAGE_START "cannot write '" TEST_PATH "': No space left on device.\n");
  return test_files_report("checkpoint_resume()", wrong_count, FIRST_LINES THREE_PARTS, "a full disk doesn't keep a run from going on, and no part is lost");
}

/**
 * Check a file that can't be cut: it is refused, no part is marked, and nothing is lost.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_failed_cut(void) {
  static const char text[] = FIRST_LINES THREE_PARTS "1,0.0031";
  struct taken_parts parts = {.count = 0};
  int wrong_count = test_files_write(text);
  planned_calls_start((struct call_plan){.cut_error = EIO});
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_resume(&test_run, take_part, &parts) != NULL;
  wrong_count += !kept_messages_are(MESSAGE_START "cannot write '" TEST_PATH "': Input/output error.\n");
  (void)planned_calls_stop(); // The message says that the plan was followed.
  return test_files_report("checkpoint_resume()", wrong_count, text, "a file that can't be cut");
}

/**
 * Close a file whose descriptor is closed already: a write that comes only then can be lost.
 *
 * @return int
 *   The number of failures.
 */
static int check_failed_close(void) {
  static const char *const cells[] = {"a", "1"};
  struct full_disk disk;
  int wrong_count = test_files_prepare();
  struct checkpoint *checkpoint = checkpoint_create(&test_run);
  wrong_count += checkpoint_add(checkpoint, 1, cells, CELL_LIMIT);
  wrong_count += test_files_fill_disk(&disk, TEST_PATH);
  test_files_empty_disk(&disk);
  wrong_count += close(disk.descriptor) != 0;
  wrong_count += kept_messages_start();
  wrong_count += checkpoint_close(checkpoint) != 1;
  wrong_count += !kept_messages_are(MESSAGE_START "cannot write '" TEST_PATH "': Bad file descriptor.\n");
  return test_files_report("checkpoint_close()", wrong_count, FIRST_LINES "1,a,1\n", "a file that can't be closed");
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
  failures += check_cut_letters();
  failures += check_zero_bytes();
  failures += check_counts();
  failures += check_unreadable_files();
  failures += check_failed_starts();
  failures += check_disk_that_fills("1");
  failures += check_disk_that_fills(long_cell);
  failures += check_full_disk_later();
  failures += check_failed_cut();
  failures += check_unwritable_file();
  failures += check_failed_close();
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
