# Upgrading libcheckpoint

What a program has to change for each new major version of libcheckpoint, with the newest first.

## From version 2 to version 3

A run that version 2 has begun goes on with version 3: the file is the same. Every call compiles as
before, so look at these yourself:

- **`checkpoint_add()` has three answers.** A program that compares them with 0 does the same as
  before. One that compares them with 1 has to choose:

  | Version 2 | Version 3 |
  |---|---|
  | 0: the part is in the file | `CHECKPOINT_PART_WRITTEN`, which is 0 |
  | 1: the part is refused, and the run misses it | `CHECKPOINT_PART_REFUSED` |
  | 1: the part is given, but the file misses it | `CHECKPOINT_PART_NOT_WRITTEN` |

- **The file is opened once.** `checkpoint_count()` and `checkpoint_resume()` opened its path a
  second time to read it. When another file stood there by then, a run took the parts of that one,
  and `checkpoint_count()` failed when the file had just been deleted. Now both stay with the file
  that they opened.
- **A device without an end,** such as `/dev/zero`, is refused. It was read until the memory was
  gone.
- **Some messages have other words.** A wrong value is named by its number, with one cause. A file
  that is in use can be in use by the same program. And a file that was taken away while it was
  opened isn't called one that is in use any more.

## From version 1 to version 2

A run that version 1 has begun goes on with version 2: the file is the same. The libraries that this
one needs have new major versions too, see [Requirements](README.md#requirements). When your program
calls them itself, the file `UPGRADING.md` of each one says what changes.

**What the compiler doesn't find.** These calls look the same, and do something else:

| Call | Version 1 | Version 2 |
|---|---|---|
| `checkpoint_create()` where there is a file | replaced it, and its parts were lost | returns NULL, and the file stays. `checkpoint_overwrite()` replaces it |
| `checkpoint_count()` of a file that can be read and not written | gave `CHECKPOINT_STOPPED` | gives `CHECKPOINT_FAILURE`, because no run can go on with it |
| `checkpoint_count()` without a file, or after a failure | left the number as it was | sets it to 0 |

**What the compiler finds:**

| Version 1 | Version 2 |
|---|---|
| `checkpoint_resume(&run, take_part, context, is_finished)` | `checkpoint_resume(&run, take_part, context)` |
| the type `checkpoint_taker` | `checkpoint_take_function`. A program that only hands its function over compiles as before |
| `is_finished[part]` | `checkpoint_has_part(checkpoint, part)`, in a new run too |
| `checkpoint_close(checkpoint, 0)` | `checkpoint_close(checkpoint)` |
| `checkpoint_close(checkpoint, 1)` | `checkpoint_finish(checkpoint)` |

The two functions that end a run also have other rules:

- **`checkpoint_finish()` asks whether the run is complete.** `checkpoint_close(checkpoint, 1)`
  deleted the file whichever parts were missing. Now it stays then, and the function returns 1. A
  part that couldn't be written isn't missing: the program has it.
- **`checkpoint_close()` deletes a file without a part.** A program that closed such a run as
  complete, to get rid of the file, doesn't need to do that any more.
- **`checkpoint_close()` returns 1 when the next start will miss something:** after a part that
  couldn't be written, and when the path doesn't lead to the file any more, because somebody has
  deleted it. Both gave 0.

Two more things are different on the disk:

- **A new file has the ending `.unfinished`** until its first lines are complete, and not `.new`.
  When version 1 was stopped at that moment, its `.new` file stays, and you can delete it.
- **On a drive without locks,** version 1 refused every file. Version 2 goes on, and sends a warning
  to liblogger.
