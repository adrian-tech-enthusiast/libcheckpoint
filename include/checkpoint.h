/**
 * @file checkpoint.h
 * @brief Keeps the finished parts of a long calculation in a file, so that it can go on
 *   after a stop.
 *
 * The calculation, a run, has a number of parts that don't depend on each other. The
 * result of each part is a few short texts, its cells. The library writes them to the
 * file as soon as the caller has them, and gives them back when the run goes on.
 *
 * The file is a text that a person can read: one line for each value that the results
 * depend on, and then one line for each finished part, in the order in which they
 * finish: its number and its cells, as comma-separated values.
 *
 *     seed: 7
 *     input: measurements.txt
 *     3,0.25,yes
 *     0,0.5,no
 *
 * What the file promises:
 * - Only a line end says that a part is complete. What stands behind the last one was
 *   cut off by a stop, and is left out, also when it could be read.
 * - The end of the program, however it comes, loses no part that checkpoint_add() has
 *   taken. A power failure can lose what the system hasn't written to the disk yet,
 *   which is mostly the last half minute. The zero bytes that it can leave at the end of
 *   the file belong to what was cut off.
 * - A run that goes on uses the same file. It takes away what was cut off, and writes
 *   nothing before its next part. So a second stop loses no more than the first one, and a
 *   full disk doesn't keep a run from going on.
 * - A file of another run is refused, and stays as it was.
 * - Only one program has the file at a time. checkpoint_create() and checkpoint_resume()
 *   refuse it while it is open, also for a second start in the same program. That ends with
 *   checkpoint_close(), and when the program ends or is killed.
 *
 * What stays with the caller:
 * - What a part is, and what its cells mean. A number comes back with the same bits when
 *   it is written with 17 digits, "%.17g", or with "%a".
 * - The threads. One at a time may call a function with the same checkpoint.
 * - A file system without locks, such as some network drives. Two programs with the same
 *   file aren't noticed there, and write over each other's parts, so that the file is mostly
 *   refused later.
 * - A child that fork() makes while the file is open. It has the file too, so nobody else
 *   gets it before both have closed it or ended.
 * - What the program says to its user. The library prints nothing. A function that
 *   fails sends the reason to liblogger, with the source "checkpoint", and liblogger
 *   is silent until the program adds a destination.
 *
 * It needs a system that has POSIX's rename() and flock(), such as Linux or macOS: the file
 * of a new run takes the place of an earlier one there in one step, and a lock ends with its
 * program.
 */

#ifndef CHECKPOINT_H
#define CHECKPOINT_H

#include <stddef.h>

/**
 * One value that the results depend on, such as the seed. Its line in the file is
 * "name: text".
 */
struct checkpoint_value {

  /**
   * Its name. It isn't empty, doesn't begin with a digit, and has no colon and no line
   * break.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The value. It has no line break. A long one, such as a table of settings, is given
   * as its checksum.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * The run that a file belongs to.
 */
struct checkpoint_run {

  /**
   * The path of the file. Its folder has to be there. The file of a new run has ".new"
   * behind this path until its first lines are complete.
   *
   * @var const char *path.
   */
  const char *path;

  /**
   * Every value that the results depend on, in the order of the file. What isn't here
   * isn't compared, and a run with another value would go on with the wrong parts.
   *
   * @var const struct checkpoint_value *values.
   */
  const struct checkpoint_value *values;

  /**
   * How many values there are, at least 1.
   *
   * @var size_t value_count.
   */
  size_t value_count;

  /**
   * How many parts the complete run has, at least 1. Their numbers begin at 0. A run
   * with more parts can go on with the file of one with fewer. When it must not, the
   * number belongs to the values too.
   *
   * @var size_t part_count.
   */
  size_t part_count;

  /**
   * The most cells that a part has.
   *
   * @var size_t max_cell_count.
   */
  size_t max_cell_count;
};

/**
 * What checkpoint_count() found.
 */
enum checkpoint_status {

  /**
   * No file: a new run can begin.
   */
  CHECKPOINT_NONE,

  /**
   * The file of a run that was stopped.
   */
  CHECKPOINT_STOPPED,

  /**
   * No answer: there may be a file, but it can't be read.
   */
  CHECKPOINT_FAILURE
};

/**
 * The open file of a run.
 */
struct checkpoint;

/**
 * Takes a part that is in the file of a run that was stopped.
 *
 * @param size_t part
 *   The part's number. It is below the run's part_count, and comes once.
 * @param const char *const *cells
 *   The part's cells. They are only there during the call.
 * @param size_t cell_count
 *   How many there are, at most the run's max_cell_count.
 * @param void *context
 *   What the caller gave for it.
 *
 * @return int
 *   0 when it took the part; any other number when the cells are none that this run can
 *   have written.
 */
typedef int (*checkpoint_taker)(size_t part, const char *const *cells, size_t cell_count, void *context);

/**
 * Tell whether a run was stopped, and how many parts its file has. So a program doesn't
 * write over the work of hours by mistake.
 *
 * It doesn't ask which run it was: checkpoint_resume() compares the values. Nor does it
 * ask whether a program has the file open. Every file that is there counts as one of a run.
 *
 * @param const char *path
 *   The path of the file.
 * @param size_t *part_count_out
 *   Receives the number of parts that are complete in the file, for CHECKPOINT_STOPPED
 *   only. It can be 0.
 *
 * @return enum checkpoint_status
 *   CHECKPOINT_NONE when there is no file, and CHECKPOINT_STOPPED when there is one.
 *   CHECKPOINT_FAILURE when a pointer is NULL, the file can't be read, anything stands
 *   behind a zero byte in it, or the memory is missing.
 */
enum checkpoint_status checkpoint_count(const char *path, size_t *part_count_out);

/**
 * Start the file of a new run. A file that is there is replaced: ask checkpoint_count()
 * before.
 *
 * The file gets its name when its first lines are complete. So a stop at any moment
 * leaves the earlier file, or a new one that can be read.
 *
 * @param const struct checkpoint_run *run
 *   The run. It isn't needed any more after the call.
 *
 * @return struct checkpoint*
 *   The open file, which checkpoint_close() closes. NULL when the run is refused, another
 *   program has the file, the file or an earlier one can't be written, or the memory is
 *   missing. An earlier file is then as it was.
 */
struct checkpoint *checkpoint_create(const struct checkpoint_run *run);

/**
 * Go on with the file of a run that was stopped.
 *
 * The values at its top must be those of the run, in the same order. Each part must be
 * one of the run, come once, and have cells that the caller's function takes. Only what
 * stands behind the last line end is left out, and that part has to be calculated again.
 * It is cut off the file, so that the next part stands at the end.
 *
 * @param const struct checkpoint_run *run
 *   The run. It isn't needed any more after the call.
 * @param checkpoint_taker taker
 *   Gets the cells of each part, in the order of the file. When the file is refused
 *   later, it has had some of them.
 * @param void *context
 *   Handed to it as it is.
 * @param int *is_finished
 *   Receives 1 for each part that is in the file, and 0 for every other: part_count
 *   numbers. After a failure, all of them are 0, unless the run itself was refused.
 *
 * @return struct checkpoint*
 *   The open file, which checkpoint_close() closes. NULL when an argument, the run or
 *   the file is refused, another program has the file, it can't be read or written, or the
 *   memory is missing. The file then still has every complete line.
 */
struct checkpoint *checkpoint_resume(const struct checkpoint_run *run, checkpoint_taker taker, void *context, int *is_finished);

/**
 * Add a finished part, and hand it to the system at once.
 *
 * After a part that couldn't be written, as on a full disk, no other one is: it would
 * stand behind a piece of a line. The parts from before stay in the file. The reason is
 * logged once.
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part
 *   The part's number, below the run's part_count.
 * @param const char *const *cells
 *   Its cells. None has a line break; every other character may be in one. It can be
 *   NULL when there are none.
 * @param size_t cell_count
 *   How many there are, at most the run's max_cell_count.
 *
 * @return int
 *   0 when the part is in the file. 1 when it can't be written, or when it is refused:
 *   a pointer is NULL, the run doesn't have the part, the file has it already, or its
 *   cells are too many or have a line break. A refused part changes nothing.
 */
int checkpoint_add(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count);

/**
 * Close the file. That of a complete run is deleted, and any other one stays, so that
 * the run can go on.
 *
 * @param struct checkpoint *checkpoint
 *   The open file, which is freed in every case. NULL does nothing.
 * @param int is_complete
 *   Not 0 when the results of the whole run are safe somewhere else.
 *
 * @return int
 *   0 on success. 1 when the file of a complete run can't be deleted, or when a file that
 *   stays may have lost a part.
 */
int checkpoint_close(struct checkpoint *checkpoint, int is_complete);

#endif // CHECKPOINT_H
