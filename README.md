# libcheckpoint

| **Language** | **Coverage** |
|---|---|
| ![C11](.github/language.svg) | [![coverage](.github/coverage.svg)](https://github.com/adrian-tech-enthusiast/libcheckpoint/actions/workflows/unit-tests.yml) |

A C library that lets a long calculation go on after a stop. The calculation consists of parts that
don't depend on each other, such as 200 simulations or 10,000 files. The library writes each
finished part to a file at once. When the program was killed or has crashed, it starts again, and
only the parts that were running are lost. A power failure can also take the parts of the last half
minute, and they are calculated again too.

## Features

- **A part that was cut off is noticed:** a program can stop in the middle of a
  number, and `0.0031` instead of `0.0031415` can still be read. Only a line
  end says that a part is complete.
- **The file of another run is refused:** it begins with the values that the
  results depend on, such as the seed. When one is different, the library says
  which one, and leaves the file as it was.
- **A file that is in use is refused:** a program that is started twice by mistake
  would write over its own parts. The second start is told so instead. When the
  first program ends or is killed, the file is free again.
- **There is always a file that can be read:** that of a new run gets its name
  when its first lines are on the disk. A stop at that moment, a full disk or a
  power failure leaves the earlier one.
- **Nothing is replaced by mistake:** `checkpoint_create()` refuses a file that is
  there, and `checkpoint_finish()` keeps the file of a run that misses a part.
- **A second stop loses no more than the first:** a run goes on in the same
  file. It only takes away what was cut off, and writes nothing before its next
  part.
- **A full disk spoils nothing:** after a part that couldn't be written, no
  other one is, because it would stand behind a piece of a line.
- **A person can read the file:**

  ```text
  seed: 7
  input: measurements.txt
  3,0.25,yes
  0,0.5,no
  ```

- **It prints nothing:** each function returns whether it worked, and sends the
  reason to [liblogger](https://github.com/adrian-tech-enthusiast/liblogger),
  which is silent until the program adds a destination.

## Standards and papers

| Source | What the library takes from it | Where |
|---|---|---|
| Yakov Shafranovich, [RFC 4180: Common Format and MIME Type for Comma-Separated Values (CSV) Files](https://www.rfc-editor.org/rfc/rfc4180) (2005), section 2 | how the cells of a part stand on their line: the commas, and the quotes around a cell that needs them | `checkpoint_add()`, `checkpoint_resume()` |
| The Open Group, [POSIX.1-2024, `rename()`](https://pubs.opengroup.org/onlinepubs/9799919799/functions/rename.html) | a file takes the place of another one in one step, so that one of the two is always there | `checkpoint_create()`, `checkpoint_overwrite()` |

What is different:

- **A cell has no line break,** which RFC 4180 allows between quotes. Here a line
  end says that a part is complete, and a line break inside a cell would say it
  too early.
- **A line ends with LF** and not with CRLF.
- **A file can have other forms of cells than the library writes,** such as quotes
  that nothing asks for: `2,"0.25"` is read like `2,0.25`.
- **The first lines aren't comma-separated values:** they are `name: text`.
- **It needs a system with POSIX's `rename()`,** such as Linux or macOS. The C
  standard leaves open what `rename()` does when there is a file with the new
  name. It also needs `flock()`, which isn't part of POSIX, but Linux, macOS and
  the BSDs have it.

## Requirements

You need a C compiler, such as `gcc` or `clang`. These libraries come first:

| Library | Version | What it does here |
|---|---|---|
| [liballocator](https://github.com/adrian-tech-enthusiast/liballocator#installation) | [3.2.2](https://github.com/adrian-tech-enthusiast/liballocator/releases/tag/v3.2.2) or later | gives the memory, and lets your program replace where it comes from |
| [libstr](https://github.com/adrian-tech-enthusiast/libstr#installation) | [5.7.0](https://github.com/adrian-tech-enthusiast/libstr/releases/tag/v5.7.0) or later | reads the number of a part, puts the first lines together, and shortens a text for a message |
| [liblogger](https://github.com/adrian-tech-enthusiast/liblogger#installation) | [2.0.3](https://github.com/adrian-tech-enthusiast/liblogger/releases/tag/v2.0.3) or later | gets the reason when a function fails |
| [libfile](https://github.com/adrian-tech-enthusiast/libfile#installation) | [3.5.0](https://github.com/adrian-tech-enthusiast/libfile/releases/tag/v3.5.0) or later | gives a new file its name when it is complete, and reads, opens, locks, closes and deletes it |
| [libcsv](https://github.com/adrian-tech-enthusiast/libcsv#installation) | [4.1.0](https://github.com/adrian-tech-enthusiast/libcsv/releases/tag/v4.1.0) or later | writes and reads the cells of a part |

The build also needs these two. `.github/build.sh` fetches them. A program that uses libcheckpoint
doesn't need them:

| Library | Version | What it does here |
|---|---|---|
| [libnum](https://github.com/adrian-tech-enthusiast/libnum#installation) | [1.6.0](https://github.com/adrian-tech-enthusiast/libnum/releases/tag/v1.6.0) or later | is only a header, and the libraries above need it |
| [libstatemachine](https://github.com/adrian-tech-enthusiast/libstatemachine#installation) | [2.2.0](https://github.com/adrian-tech-enthusiast/libstatemachine/releases/tag/v2.2.0) or later | is compiled into libcsv, which reads its text with it |

The tests also need libtest and libprng.

## Installation

The newest version is on the
[releases page](https://github.com/adrian-tech-enthusiast/libcheckpoint/releases).
Install the libraries above first. These commands then install version 3.0.0:

1. Download the library and its header:

   ```bash
   VERSION=v3.0.0
   sudo curl -fL https://raw.githubusercontent.com/adrian-tech-enthusiast/libcheckpoint/$VERSION/include/checkpoint.h -o /usr/local/include/checkpoint.h
   sudo curl -fL https://github.com/adrian-tech-enthusiast/libcheckpoint/releases/download/$VERSION/libcheckpoint.so -o /usr/local/lib/libcheckpoint.so
   ```

2. Tell the system where the library is. The second command prints the path
   when it is found:

   ```bash
   sudo ldconfig
   ldconfig -p | grep libcheckpoint.so
   ```

To put the library into your program instead, link `libcheckpoint.a` from the same release, and the
other libraries after it, in this order:

```bash
gcc -o my_program my_program.c libcheckpoint.a libcsv.a libfile.a libstr.a liblogger.a liballocator.a
```

To build the library yourself, clone the repository, run `.github/build.sh`, and then
`sudo .github/build.sh install`, which writes to `/usr/local`, or to the folder in `PREFIX`.

## Usage

### Example

It adds up 1/n² for the first eight million numbers, in eight parts. For all numbers, the sum would
be π²/6, or 1.644934067. To show a stop, the first call of `add_up()` ends after three parts. The
second one finds them in the file, and calculates only the other five:

```c
#include <stdio.h>
#include <stdlib.h>
#include <checkpoint.h>
#include <strutils.h>

#define PART_COUNT 8
#define NUMBERS_PER_PART 1000000

// The library calls it for each part that is in the file.
static int take_sum(size_t part, const char *const *cells, size_t cell_count, void *context) {
  double *sums = context;
  if (cell_count != 1) {
    return 1;
  }
  return (st_parse_double(cells[0], &sums[part]) == ST_NUMBER_READ) ? 0 : 1;
}

// Go on with the file of a run that was stopped, or start a new one.
static struct checkpoint* open_run(const struct checkpoint_run *run, double *sums) {
  size_t finished_count = 0;
  enum checkpoint_status status = checkpoint_count(run->path, &finished_count);
  if (status == CHECKPOINT_NONE) {
    return checkpoint_create(run);
  }
  if (status == CHECKPOINT_FAILURE) {
    return NULL;
  }
  printf("Going on with %zu finished parts.\n", finished_count);
  return checkpoint_resume(run, take_sum, sums);
}

static double calculate_sum(size_t part) {
  double sum = 0.0;
  for (size_t i = NUMBERS_PER_PART; i > 0; i--) {
    double number = (double)(part * NUMBERS_PER_PART + i);
    sum += 1.0 / (number * number);
  }
  return sum;
}

// Add a part as soon as its sum is there. When it can't be written, as on a full disk, the
// calculation goes on, and only the file misses the part. A part that is refused is a mistake
// in this program, and checkpoint_finish() would say that it is missing.
static void add_sum(struct checkpoint *checkpoint, size_t part, double sum) {
  char number[ST_DOUBLE_TEXT_SIZE];
  (void)st_write_double(sum, number, sizeof(number)); // The room fits every number.
  const char *const cells[] = {number};
  if (checkpoint_add(checkpoint, part, cells, 1) != 0) {
    fprintf(stderr, "Part %zu isn't in the file.\n", part);
  }
}

// Calculate the parts that are missing, but only the first most_parts of them. It gives the
// number of those that are missing afterwards.
static size_t calculate_parts(struct checkpoint *checkpoint, size_t most_parts, double *sums) {
  size_t calculated_count = 0;
  size_t missing_count = 0;
  for (size_t part = 0; part < PART_COUNT; part++) {
    if (checkpoint_has_part(checkpoint, part)) {
      continue;
    }
    if (calculated_count == most_parts) {
      missing_count++;
      continue;
    }
    sums[part] = calculate_sum(part);
    add_sum(checkpoint, part, sums[part]);
    calculated_count++;
  }
  printf("Calculated %zu parts.\n", calculated_count);
  return missing_count;
}

static void print_total(const double *sums) {
  double total = 0.0;
  for (size_t part = PART_COUNT; part > 0; part--) {
    total += sums[part - 1];
  }
  printf("The sum is %.9f.\n", total);
}

static int add_up(size_t most_parts) {
  // Everything that the results depend on stands in the file.
  const struct checkpoint_value values[] = {{"formula", "1/(n*n)"}, {"numbers per part", "1000000"}};
  const struct checkpoint_run run = {.path = "sums.txt", .values = values, .value_count = 2, .part_count = PART_COUNT, .max_cell_count = 1};
  double sums[PART_COUNT] = {0.0};
  struct checkpoint *checkpoint = open_run(&run, sums);
  if (checkpoint == NULL) {
    fprintf(stderr, "Cannot use the file '%s'.\n", run.path);
    return 1;
  }
  if (calculate_parts(checkpoint, most_parts, sums) > 0) {
    // The run isn't complete, and goes on later.
    return checkpoint_close(checkpoint);
  }

  // The file goes only when all results are safe, here on the screen.
  print_total(sums);
  return checkpoint_finish(checkpoint);
}

int main(void) {
  if (add_up(3) != 0 || add_up(PART_COUNT) != 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
```

It prints:

```text
Calculated 3 parts.
Going on with 3 finished parts.
Calculated 5 parts.
The sum is 1.644933942.
```

### What to know

- **Name everything that the results depend on:** the settings, the seed, the
  version of the program. The library can only refuse a run whose values are
  different. A long one, such as an input file, is given as its checksum.
- **A number comes back with the same bits** when `st_write_double()` writes it and
  `st_parse_double()` reads it, as in the example. Both are functions of
  [libstr](https://github.com/adrian-tech-enthusiast/libstr). `printf()` with `%.17g` or `%a` does
  the same, but it uses the comma of the language that a program sets with `setlocale()`.
- **Several threads can calculate,** but one at a time may call
  `checkpoint_add()`. Put it into a critical section.
- **Some network drives have no locks.** The run goes on there, and a warning says
  so to liblogger. Two programs with the same file aren't noticed, and write over
  each other's parts. The next start mostly refuses the file then, so make sure
  that the first program has ended.
- **`checkpoint_add()` has three answers:** the part is written, it is refused, or
  it is given but not written. Only the first one is 0. A refused part, such as one
  with a line break in a cell, doesn't count, and the run is never complete without it.
- **A part that couldn't be written is given all the same:** the program has its
  result, and only the file misses it. No later part is written either, also when
  there is room again. So a run can be finished on a full disk. `checkpoint_close()`
  returns 1 then, because the next start would calculate those parts again.
- **A run without a part leaves no file:** `checkpoint_close()` deletes it, because
  there is nothing to go on with.
- **The path has to lead to the run's file until its end.** `checkpoint_close()` and
  `checkpoint_finish()` return 1 when somebody has deleted, moved or replaced the file, and leave
  alone what stands there, such as the file of another run. So a program with a relative path
  doesn't change its folder meanwhile.
- **A symbolic link:** when the path is one, `checkpoint_finish()` deletes the link, and the file
  behind it stays.
- **After `fork()`,** the child has the open file too. Nobody else gets it before
  both have closed it or ended.
- **A power failure** can also take the parts of the last half minute: the system has them by then,
  but mostly not yet the disk. They are calculated again. Some file systems leave zero bytes in
  their place. Behind the last line, the library cuts them off. Before a later line, they make the
  file a wrong one, and it is refused.
- **The whole file is read into the memory** when the run goes on. A device that never ends, such
  as `/dev/zero`, is refused.

### Compiling

Save the example as `my_program.c`, and link it with the libraries:

```bash
gcc -o my_program my_program.c -lcheckpoint -lcsv -lfile -lstr -llogger -lallocator
```

## API

Each function is described in [`include/checkpoint.h`](include/checkpoint.h).

| Function | What it does |
|---|---|
| `enum checkpoint_status checkpoint_count(const char *path, size_t *part_count_out)` | Tells whether a run was stopped, and how many parts its file has: `CHECKPOINT_NONE`, `CHECKPOINT_STOPPED`, or `CHECKPOINT_FAILURE` when the file can't be read and written. |
| `struct checkpoint* checkpoint_create(const struct checkpoint_run *run)` | Starts the file of a new run; NULL on failure, also when there is a file already. |
| `struct checkpoint* checkpoint_overwrite(const struct checkpoint_run *run)` | Starts the file of a new run, in the place of an earlier one; NULL on failure, also when another program has the file. |
| `struct checkpoint* checkpoint_resume(const struct checkpoint_run *run, checkpoint_take_function take_part, void *context)` | Goes on with the file of a run that was stopped, and gives each part to `take_part`; NULL when the file is of another run, is in use, or can't be read and written. |
| `int checkpoint_has_part(const struct checkpoint *checkpoint, size_t part)` | Tells whether a part was in the file, or was given to `checkpoint_add()`: 1 or 0. |
| `enum checkpoint_part_status checkpoint_add(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count)` | Adds a finished part: `CHECKPOINT_PART_WRITTEN`, which is 0, `CHECKPOINT_PART_REFUSED`, or `CHECKPOINT_PART_NOT_WRITTEN` when it is given, but the file misses it. |
| `int checkpoint_close(struct checkpoint *checkpoint)` | Closes the file and keeps it, so that the run can go on; a file without a part is deleted. 0 when every part that was given is in the file. |
| `int checkpoint_finish(struct checkpoint *checkpoint)` | Closes and deletes the file of a complete run; 0 on success. With parts missing, it does what `checkpoint_close()` does, and returns 1. |

`struct checkpoint_run` has the path of the file, the values that the results
depend on, the number of parts, and the most cells of a part. `struct
checkpoint_value` is a name and a text. `struct checkpoint` is opaque.

## How it is built

Each file of `src/` is one part, and each one calls only those above it. The first four are for the
library itself:

| File | What it does |
|---|---|
| `messages.c` | sends a reason to liblogger, with the end of the path when it is about a file |
| `run_values.c` | checks what the caller says about a run, writes its values as the first lines of the file, and compares them with those of an earlier file |
| `run_file.c` | has the file of a run: starts it, opens it so that no other program has it, reads its complete lines, and cuts off the piece behind them |
| `parts.c` | has the line of a part: checks its cells, writes it, reads it again, and counts the lines. It knows nothing about the run |
| `open_run.c` | has the open run: its memory, which parts it has, how those of the file are read, and how a new one comes into it. Only this file marks a part as given |
| `run_start.c` | begins a run: counts the parts of a file, starts a new one, or goes on with one that was stopped |
| `run_end.c` | ends a run: its file stays, so that the run can go on, or is deleted |

So `checkpoint_resume()` in `run_start.c` lets `run_values.c` check the run, and gets the memory
from `open_run.c`. `run_file.c` opens and locks the file, and reads its complete lines as one text.
`run_values.c` compares the lines at the top. `open_run.c` lets `parts.c` read each line after them,
hands its cells to the caller's function, and marks the part. In the end, `run_file.c` cuts off what
stands behind the last complete line. From then on, `checkpoint_add()` in `open_run.c` lets
`parts.c` write each new part to the end of the file.

The file is opened once. It is read, cut and written through the same stream, so another file that
takes its place at the path meanwhile is neither read nor changed.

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
one needs have new major versions too, see [Requirements](#requirements). When your program calls
them itself, their READMEs say what changes.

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

## Contributing

Bug reports and pull requests are welcome.

1. Fork the repository, and create a branch for your change.
2. Make the change with a test for it, and run `.github/build.sh`, which builds the library and runs
   the tests.
3. Open a pull request that says what you changed and why.

## License

[GNU General Public License v3.0](LICENSE).

## Contact

Mr. Adrián Morelos, <adrian.tech.enthusiast@gmail.com>
