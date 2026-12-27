/**
 * @file checkpoint_fields.h
 * @brief What the library knows about the open file of a run.
 */

#ifndef CHECKPOINT_FIELDS_H
#define CHECKPOINT_FIELDS_H

#include <stdio.h>
#include "../include/checkpoint.h"

/**
 * The open file of a run.
 */
struct checkpoint {

  /**
   * The path of the file.
   *
   * @var char *path.
   */
  char *path;

  /**
   * The stream; NULL until the file is open.
   *
   * @var FILE *stream.
   */
  FILE *stream;

  /**
   * How many parts the run has.
   *
   * @var size_t part_count.
   */
  size_t part_count;

  /**
   * For each part, 1 when it was in the file or was given to checkpoint_add(), also when
   * its write failed.
   *
   * @var unsigned char *is_given.
   */
  unsigned char *is_given;

  /**
   * How many parts are in the file.
   *
   * @var size_t written_count.
   */
  size_t written_count;

  /**
   * The most cells of a part.
   *
   * @var size_t max_cell_count.
   */
  size_t max_cell_count;

  /**
   * The room for a line: the number of the part, and then its cells.
   *
   * @var const char **line.
   */
  const char **line;

  /**
   * 1 when a part couldn't be written. A piece of it can be at the end of the file.
   *
   * @var int is_broken.
   */
  int is_broken;
};

#endif // CHECKPOINT_FIELDS_H
