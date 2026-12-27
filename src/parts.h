/**
 * @file parts.h
 * @brief The line of a part: check a part and write it, count the lines, and read them again.
 */

#ifndef PARTS_H
#define PARTS_H

#include <stddef.h>
#include "../include/checkpoint.h"

/**
 * What the reading of a file needs: the run, and where its parts go. The library reads a part,
 * and the caller's function takes it.
 */
struct checkpoint_reading {

  /**
   * The run, as the caller gave it.
   *
   * @var const struct checkpoint_run *run.
   */
  const struct checkpoint_run *run;

  /**
   * The open run, which marks each part that was read.
   *
   * @var struct checkpoint *checkpoint.
   */
  struct checkpoint *checkpoint;

  /**
   * The caller's function, which gets the cells.
   *
   * @var checkpoint_take_function take_part.
   */
  checkpoint_take_function take_part;

  /**
   * What it gets with them.
   *
   * @var void *context.
   */
  void *context;
};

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
 * Read the parts of a run that was stopped.
 *
 * @param const struct checkpoint_reading *reading
 *   The run, and where its parts go.
 * @param const char *lines
 *   The complete lines behind those of the values.
 *
 * @return int
 *   0 on success; otherwise 1, with the reason logged.
 */
int checkpoint_internal_read_parts(const struct checkpoint_reading *reading, const char *lines);

#endif // PARTS_H
