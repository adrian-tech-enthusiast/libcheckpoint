/**
 * @file parts.h
 * @brief Count, take, check and write the parts of a run, one on each line.
 */

#ifndef PARTS_H
#define PARTS_H

#include <stddef.h>
#include "../include/checkpoint.h"

/**
 * Where the parts of a file go while it is read.
 */
struct checkpoint_reading {

  /**
   * The open file, for the numbers of its run.
   *
   * @var struct checkpoint *checkpoint.
   */
  struct checkpoint *checkpoint;

  /**
   * The caller's function, which gets the cells.
   *
   * @var checkpoint_take_function taker.
   */
  checkpoint_take_function taker;

  /**
   * What it gets with them.
   *
   * @var void *context.
   */
  void *context;
};

/**
 * Count the parts in the lines of a file, whatever run they are of.
 *
 * @param const char *text
 *   The complete lines.
 *
 * @return size_t
 *   Their number.
 */
size_t checkpoint_internal_count_parts(const char *text);

/**
 * Take the parts of a run that was stopped.
 *
 * @param const struct checkpoint_reading *reading
 *   Where the parts go.
 * @param const struct checkpoint_run *run
 *   The run.
 * @param const char *lines
 *   The complete lines behind those of the values.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged.
 */
int checkpoint_internal_take_parts(const struct checkpoint_reading *reading, const struct checkpoint_run *run, const char *lines);

/**
 * Tell why a part can't be added.
 *
 * @param const struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part
 *   The number of the part.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 *
 * @return const char*
 *   The reason; NULL when the part is right.
 */
const char* checkpoint_internal_check_part(const struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count);

/**
 * Write a part on a line of its own, and hand it to the system.
 *
 * @param struct checkpoint *checkpoint
 *   The open file.
 * @param size_t part
 *   The number of the part.
 * @param const char *const *cells
 *   Its cells.
 * @param size_t cell_count
 *   How many there are.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason in errno. A piece of the line can be in the
 *   file then.
 */
int checkpoint_internal_write_part(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count);

#endif // PARTS_H
