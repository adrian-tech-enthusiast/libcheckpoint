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
 * The error of the replaced file_cut(); 0 for libfile's own.
 */
static int cut_error;

/**
 * libfile's own file_cut(), under the name that the linker gives it.
 *
 * @param FILE *stream
 *   The open file.
 * @param size_t length
 *   How many bytes stay.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __real_file_cut(FILE *stream, size_t length);

/**
 * Take the place of file_cut(): it fails when the test asks for it.
 *
 * @param FILE *stream
 *   The open file.
 * @param size_t length
 *   How many bytes stay.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno.
 */
int __wrap_file_cut(FILE *stream, size_t length);

/** {@inheritdoc} */
int __wrap_file_cut(FILE *stream, size_t length) {
  if (cut_error != 0) {
    errno = cut_error;
    return 1;
  }
  return __real_file_cut(stream, length);
}

/**
 * A check: runs its checks and returns how many things were wrong.
 */
typedef int (*check_function)(void);

/**
 * Run a check, and count a file that stayed open while it ran.
 *
 * @param check_function check
 *   The check.
 *
 * @return int
 *   How many things were wrong, and 1 more when a file stayed open.
 */
static int run_checked(check_function check) {
  int before_count = test_files_open_descriptor_count();
  int failures = check();
  int after_count = test_files_open_descriptor_count();
  return failures + test_files_file_stayed_open(before_count, after_count);
}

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
  wrong_count += (checkpoint_resume(&test_run, take_part, &parts, parts.is_finished) != NULL);
  wrong_count += (kept_messages_are(expected) == 0);
  wrong_count += (test_files_are_bytes(cut->bytes, cut->length) == 0);
  return (wrong_count == 0) ? 0 : 1;
}

/**
 * Compare what came from a cut file with the lines that are complete in it.
 *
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
static int compare_parts(const struct taken_parts *parts, size_t line_count, const char *new_cells) {
  static const size_t numbers[] = {3, 0, 4};
  static const char *const kept_cells[] = {"d=1|-0.5|", "a, b|0.25|", "c|1e-300|"};
  int expected_marks[PART_COUNT] = {0};
  int wrong_count = 0;
  for (size_t i = 0; i < line_count; i++) {
    expected_marks[numbers[i]] = 1;
    wrong_count += (strcmp(parts->cells[numbers[i]], kept_cells[i]) != 0);
  }
  size_t expected_count = line_count;
  if (new_cells != NULL) {
    expected_marks[2] = 1;
    expected_count++;
    wrong_count += (strcmp(parts->cells[2], new_cells) != 0);
  }
  wrong_count += (memcmp(parts->is_finished, expected_marks, sizeof(expected_marks)) != 0);
  wrong_count += (parts->count != expected_count);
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
  wrong_count += (stat(TEST_PATH, &before) != 0);
  wrong_count += (checkpoint_count(TEST_PATH, &counted) != CHECKPOINT_STOPPED) || (counted != line_count);
  struct checkpoint *checkpoint = checkpoint_resume(&test_run, take_part, &parts, parts.is_finished);
  wrong_count += compare_parts(&parts, line_count, NULL);
  wrong_count += (test_files_are_bytes(cut->bytes, complete_length) == 0);
  wrong_count += checkpoint_add(checkpoint, 2, &new_cell, 1);
  wrong_count += (test_files_are_bytes(expected.bytes, expected.length) == 0);
  wrong_count += checkpoint_close(checkpoint, 0);
  wrong_count += (stat(TEST_PATH, &after) != 0) || (after.st_ino != before.st_ino);

  struct taken_parts next_parts = {.count = 0};
  checkpoint = checkpoint_resume(&test_run, take_part, &next_parts, next_parts.is_finished);
  wrong_count += compare_parts(&next_parts, line_count, kept_cell);
  wrong_count += checkpoint_close(checkpoint, 0);
  wrong_count += (test_files_are_bytes(expected.bytes, expected.length) == 0);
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
  wrong_count += (kept_messages_are(expected) == 0);
  wrong_count += (test_files_are_bytes(bytes, length) == 0);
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
  wrong_count += (kept_messages_are(MESSAGE_START "cannot open '" TEST_PATH "': No such file or directory.\n") == 0);
  int failures = test_files_report("checkpoint_count() and checkpoint_resume()", wrong_count, NULL, "no file");

  static const char read_message[] = MESSAGE_START "cannot read '" TEST_PATH "': Is a directory.\n";
  static const char open_message[] = MESSAGE_START "cannot open '" TEST_PATH "': Is a directory.\n";
  static const char write_message[] = MESSAGE_START "cannot write '" TEST_PATH "': Is a directory.\n";
  char expected[MESSAGES_SIZE];
  (void)snprintf(expected, sizeof(expected), "%s%s%s", read_message, open_message, write_message);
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
  return failures;
}

/**
 * Check a file that can be read, but not be changed: one without the permission, and a
 * pipe, which has no place to go to. No part is marked.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_unwritable_files(void) {
  static const int no_marks[PART_COUNT] = {0};
  static const char text[] = FIRST_LINES THREE_PARTS;
  struct taken_parts parts = {.count = 0};
  char path[CELLS_SIZE];
  char expected[MESSAGES_SIZE];
  int descriptors[2] = {-1, -1};
  int pipe_status = pipe(descriptors);
  if (pipe_status != 0) {
    return unit_test_report("pipe()", 0, "the pipe of the test");
  }
  int wrong_count = (write(descriptors[1], text, sizeof(text) - 1) != (ssize_t)(sizeof(text) - 1));
  wrong_count += (close(descriptors[1]) != 0); // Otherwise the pipe has no end.
  (void)snprintf(path, sizeof(path), "/proc/self/fd/%d", descriptors[0]);
  (void)snprintf(expected, sizeof(expected), MESSAGE_START "cannot write '%s': Illegal seek.\n", path);
  struct checkpoint_run pipe_run = test_run;
  pipe_run.path = path;
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_resume(&pipe_run, take_part, &parts, parts.is_finished) != NULL);
  wrong_count += (kept_messages_are(expected) == 0);
  wrong_count += (memcmp(parts.is_finished, no_marks, sizeof(no_marks)) != 0);
  wrong_count += (close(descriptors[0]) != 0);
  int failures = unit_test_report("checkpoint_resume()", wrong_count == 0, "a pipe");

  // The administrator may write everywhere.
  uid_t user = geteuid();
  if (user == 0) {
    return failures + unit_test_report("checkpoint_resume()", 1, "a check is skipped, because no file is closed for the administrator");
  }
  wrong_count = test_files_write(text);
  wrong_count += (chmod(TEST_PATH, S_IRUSR) != 0);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_resume(&test_run, take_part, &parts, parts.is_finished) != NULL);
  wrong_count += (checkpoint_create(&test_run) != NULL);
  wrong_count += (kept_messages_are(MESSAGE_START "cannot open '" TEST_PATH "': Permission denied.\n" MESSAGE_START "cannot write '" TEST_PATH "': Permission denied.\n") == 0);
  wrong_count += (memcmp(parts.is_finished, no_marks, sizeof(no_marks)) != 0);
  wrong_count += (chmod(TEST_PATH, S_IRUSR | S_IWUSR) != 0);
  return failures + test_files_report("checkpoint_resume() and checkpoint_create()", wrong_count, text, "a file that may not be written");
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
 * Check a disk that is full when a run goes on: the run begins, its next part can't be
 * written, and the file has every complete line.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_full_disk_later(void) {
  static const char *const cells[] = {"a", "1"};
  static const char text[] = FIRST_LINES THREE_PARTS "1,0.0031";
  struct taken_parts parts = {.count = 0};
  int wrong_count = test_files_write(text);
  struct checkpoint *checkpoint = checkpoint_resume(&test_run, take_part, &parts, parts.is_finished);
  int descriptor = find_descriptor(TEST_PATH);
  int kept_descriptor = (descriptor < 0) ? -1 : fill_disk(descriptor);
  if (kept_descriptor < 0) {
    (void)checkpoint_close(checkpoint, 0); // The test has failed already.
    return unit_test_report("dup()", 0, "the full disk of the test");
  }
  wrong_count += (parts.count != 3);
  wrong_count += kept_messages_start();
  wrong_count += (checkpoint_add(checkpoint, 1, cells, CELL_LIMIT) != 1);
  empty_disk(descriptor, kept_descriptor);
  wrong_count += checkpoint_close(checkpoint, 0);
  wrong_count += (kept_messages_are(MESSAGE_START "cannot write '" TEST_PATH "': No space left on device.\n") == 0);
  return test_files_report("checkpoint_resume()", wrong_count, FIRST_LINES THREE_PARTS, "a full disk doesn't keep a run from going on, and no part is lost");
}

/**
 * Check a file that can't be cut: it is refused, no part is marked, and nothing is lost.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_failed_cut(void) {
  static const int no_marks[PART_COUNT] = {0};
  static const char text[] = FIRST_LINES THREE_PARTS "1,0.0031";
  struct taken_parts parts = {.is_finished = {5, 5, 5, 5, 5}};
  int wrong_count = test_files_write(text);
  wrong_count += kept_messages_start();
  cut_error = EIO;
  wrong_count += (checkpoint_resume(&test_run, take_part, &parts, parts.is_finished) != NULL);
  cut_error = 0;
  wrong_count += (kept_messages_are(MESSAGE_START "cannot write '" TEST_PATH "': Input/output error.\n") == 0);
  wrong_count += (memcmp(parts.is_finished, no_marks, sizeof(no_marks)) != 0);
  return test_files_report("checkpoint_resume()", wrong_count, text, "a file that can't be cut");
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

/**
 * Check that the count of open descriptors rises with each file opened, and falls again
 * when they are closed, past the standard streams.
 *
 * @return int
 *   The number of failed checks.
 */
static int check_open_descriptor_count(void) {
  int before_count = test_files_open_descriptor_count();
  FILE *first_stream = fopen(TEST_PATH, "wb");
  FILE *second_stream = fopen(TEST_PATH, "wb");
  FILE *third_stream = fopen(TEST_PATH, "wb");
  int open_count = test_files_open_descriptor_count();
  int wrong_count = (first_stream == NULL) || (second_stream == NULL) || (third_stream == NULL);
  wrong_count += (open_count != before_count + 3);
  int close_status = 0;
  if (first_stream != NULL) {
    close_status += (fclose(first_stream) != 0);
  }
  if (second_stream != NULL) {
    close_status += (fclose(second_stream) != 0);
  }
  if (third_stream != NULL) {
    close_status += (fclose(third_stream) != 0);
  }
  int closed_count = test_files_open_descriptor_count();
  wrong_count += (closed_count != before_count);
  return wrong_count + close_status;
}

/** {@inheritdoc} */
int run_checkpoint_unit_tests(void) {
  memset(long_cell, 'x', sizeof(long_cell) - 1);
  int prepare_status = test_files_prepare();
  int failures = unit_test_report("mkdir()", prepare_status == 0, "the folder of the tests");
  failures += run_checked(check_open_descriptor_count);
  failures += run_checked(check_new_file);
  failures += run_checked(check_cells);
  failures += run_checked(check_long_cell);
  failures += run_checked(check_refused_runs);
  failures += run_checked(check_missing_arguments);
  failures += run_checked(check_refused_parts);
  failures += run_checked(check_cut_files);
  failures += run_checked(check_refused_files);
  failures += run_checked(check_long_values);
  failures += run_checked(check_zero_bytes);
  failures += run_checked(check_counts);
  failures += run_checked(check_unreadable_files);
  failures += run_checked(check_failed_starts);
  int before_count = test_files_open_descriptor_count();
  failures += check_disk_that_fills("1");
  int after_count = test_files_open_descriptor_count();
  failures += test_files_file_stayed_open(before_count, after_count);
  before_count = test_files_open_descriptor_count();
  failures += check_disk_that_fills(long_cell);
  after_count = test_files_open_descriptor_count();
  failures += test_files_file_stayed_open(before_count, after_count);
  failures += run_checked(check_full_disk_later);
  failures += run_checked(check_failed_cut);
  failures += run_checked(check_unwritable_files);
  return failures + run_checked(check_failed_closes);
}
