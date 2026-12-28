/**
 * @file open_run.c
 * @brief The open run: its memory, which parts it has, and how a new part comes into its file.
 *   run_start.c opens it, and run_end.c ends it.
 */

#include <errno.h>
#include <stddef.h>
#include <allocator.h>
#include <strutils.h>
#include "../include/checkpoint.h"
#include "messages.h"
#include "open_run.h"
#include "parts.h"

/** {@inheritdoc} */
void checkpoint_internal_free_run(struct checkpoint *checkpoint) {
  allocator_free(checkpoint->path);
  allocator_free(checkpoint->is_given);
  allocator_free(checkpoint->line);
  allocator_free(checkpoint);
}

/** {@inheritdoc} */
struct checkpoint* checkpoint_internal_prepare_run(const struct checkpoint_run *run) {
  struct checkpoint *checkpoint = allocator_allocate(1, sizeof(*checkpoint));
  if (checkpoint == NULL) {
    checkpoint_internal_log_reason("the memory is missing.");
    return NULL;
  }
  checkpoint->path = st_copy_string(run->path);
  checkpoint->stream = NULL;
  checkpoint->part_count = run->part_count;
  checkpoint->is_given = allocator_allocate_zeroed(run->part_count, sizeof(*checkpoint->is_given));
  checkpoint->written_count = 0;
  checkpoint->max_cell_count = run->max_cell_count;
  checkpoint->line = allocator_allocate(run->max_cell_count + 1, sizeof(*checkpoint->line));
  checkpoint->is_broken = 0;
  if (checkpoint->path == NULL || checkpoint->is_given == NULL || checkpoint->line == NULL) {
    checkpoint_internal_log_reason("the memory is missing.");
    checkpoint_internal_free_run(checkpoint);
    return NULL;
  }
  return checkpoint;
}

/** {@inheritdoc} */
int checkpoint_has_part(const struct checkpoint *checkpoint, size_t part) {
  if (checkpoint == NULL) {
    checkpoint_internal_log_reason("checkpoint_has_part() needs an open file.");
    return 0;
  }
  if (part >= checkpoint->part_count) {
    checkpoint_internal_log_reason("checkpoint_has_part() was asked for a part that the run doesn't have.");
    return 0;
  }
  return checkpoint->is_given[part];
}

/** {@inheritdoc} */
int checkpoint_add(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count) {
  if (checkpoint == NULL) {
    checkpoint_internal_log_reason("checkpoint_add() needs an open file.");
    return 1;
  }
  const char *refusal = checkpoint_internal_check_part(checkpoint, part, cells, cell_count);
  if (refusal != NULL) {
    checkpoint_internal_log_reason(refusal);
    return 1;
  }

  // The caller has the part, whatever becomes of its line.
  checkpoint->is_given[part] = 1;

  // The reason was logged when it broke.
  if (checkpoint->is_broken != 0) {
    return 1;
  }
  if (checkpoint_internal_write_part(checkpoint, part, cells, cell_count) != 0) {
    checkpoint_internal_log_system_error("write", checkpoint->path, errno);
    checkpoint->is_broken = 1;
    return 1;
  }
  checkpoint->written_count++;
  return 0;
}
