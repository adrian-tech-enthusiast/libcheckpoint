# Upgrading libcheckpoint

What a program has to change for each new major version of libcheckpoint, with the newest first.

## From version 3 to version 4

A run that version 3 has begun goes on with version 4: the file is the same. The library logs
nothing any more. Each call that can be refused gives its reason in a `struct checkpoint_error`,
which is the last argument and may be NULL, and your program logs it:

```c
struct checkpoint_error error;
struct checkpoint *checkpoint = checkpoint_create(&run, &error);
if (checkpoint == NULL) {
  char text[CHECKPOINT_ERROR_TEXT_SIZE];
  checkpoint_error_text(&error, run.path, text);
  fprintf(stderr, "%s\n", text); // Or your logger: the library doesn't need liblogger any more.
}
```

**What the compiler finds:**

| Version 3 | Version 4 |
|---|---|
| `checkpoint_count(path, &count)` | `checkpoint_count(path, &count, &error)` |
| `CHECKPOINT_NONE`, `CHECKPOINT_STOPPED`, `CHECKPOINT_FAILURE` | `CHECKPOINT_NO_FILE`, `CHECKPOINT_STOPPED_RUN`, `CHECKPOINT_COUNT_FAILED`, of the type `enum checkpoint_count_status` |
| `checkpoint_create(&run)`, `checkpoint_overwrite(&run)` | the same with `&error` at the end |
| `checkpoint_resume(&run, take_part, context)` | `checkpoint_resume(&run, take_part, context, &error)` |
| a function for the parts that returns an `int`: 0, or 1 to refuse a part | one that returns an `enum checkpoint_status`: `CHECKPOINT_OK`, or for instance `CHECKPOINT_WRONG_FORM` |
| `checkpoint_add(checkpoint, part, cells, cell_count)` | `checkpoint_add(checkpoint, part, cells, cell_count, &error)` |
| `CHECKPOINT_PART_WRITTEN`, `CHECKPOINT_PART_NOT_WRITTEN`, `CHECKPOINT_PART_REFUSED` | `CHECKPOINT_OK`, `CHECKPOINT_WRITE_FAILED`, `CHECKPOINT_BAD_ARGUMENT` |
| `checkpoint_close(checkpoint)`, `checkpoint_finish(checkpoint)` | `checkpoint_close(&checkpoint, &error)`, `checkpoint_finish(&checkpoint, &error)`. They set the pointer to NULL, and give `CHECKPOINT_OK` where they gave 0 |

A program that counts, and then creates or resumes, can call `checkpoint_open()` instead, which does
all of it.

A lock of your program around `checkpoint_add()` isn't needed any more: the library has one of its
own. And `checkpoint_find_missing_parts()` lists what is left to calculate, in place of a loop over
`checkpoint_has_part()`.

A part with numbers needs no texts of your own any more: `checkpoint_add_doubles()` writes the same
line as `checkpoint_add()` with the texts of `str_write_double()`, and `checkpoint_read_doubles()`
reads it. For texts and numbers in one part, there is `checkpoint_part_start()`.

Each refusal has a status now. So a program can tell a file that is in use (`CHECKPOINT_IN_USE`)
from one of another run (`CHECKPOINT_OTHER_RUN`), or a run that misses parts
(`CHECKPOINT_INCOMPLETE`) from a file that can't be deleted (`CHECKPOINT_WRITE_FAILED`).

**What the compiler doesn't find:**

- **Each run says whether it needs a lock.** Set the field `lock` of `struct checkpoint_run` to
  `CHECKPOINT_LOCK_NEEDED`: a run without this field is refused. On a drive that gives no locks, the
  run is refused then with `CHECKPOINT_NO_LOCKS`. Version 3 logged a warning there and went on. To
  do the same, log the sentence of this refusal, and call again with `CHECKPOINT_LOCK_OPTIONAL`.
- **After a failure, `checkpoint_count()` sets the number to `SIZE_MAX`,** and no longer to 0, which
  is also the number of a file without parts.
- **A new file begins the run as soon as it has its name.** When the system couldn't write the
  folder to the disk then, version 3 refused the run, although the earlier file was gone.
- **A reason of an earlier part comes back.** After a part that couldn't be written, each later
  `checkpoint_add()` and `checkpoint_close()` give its reason once more. Version 3 logged it once.
- **A device is refused.** With `/dev/null` as its path, a run found a file without parts.
- **`checkpoint_has_part()`** says false about a part that the run doesn't have, and logged a
  message too.

These sentences have changed, for a program that compares them:

| What happened | Version 3 | Version 4 |
|---|---|---|
| the drive gives no locks | `'run.txt' has no lock, because its drive gives none. Another program that uses it isn't noticed.` | `'run.txt' can't be locked, because its drive gives no locks. Another program that uses it isn't noticed.` |
| `checkpoint_resume()` gets no function | `checkpoint_resume() needs a function that takes the parts.` | `there is no function that takes the parts.` |
| the path is a pipe | `cannot read 'run.txt': Illegal seek.` | `cannot open 'run.txt': Invalid argument.` |
| the path is `/dev/zero` | `cannot read '/dev/zero': File too large.` | `cannot open '/dev/zero': Invalid argument.` |
| the system refuses a lock for another reason than a lock of somebody else | `cannot lock 'run.txt': ...` | `cannot open 'run.txt': ...` |
| the memory is missing while a file is read | one about the file, such as `cannot read 'run.txt': Cannot allocate memory.` | `the memory is missing.` |
| `checkpoint_finish()` with parts missing, and the file is gone or can't be closed | two messages: the missing parts, and the file | the one about the file |
| a control character with two bytes in a file of another run | two spaces | one space |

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
