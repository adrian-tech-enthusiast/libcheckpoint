# libcheckpoint

| **Language** | **Coverage** |
|---|---|
| ![C11](.github/language.svg) | [![coverage](.github/coverage.svg)](https://github.com/adrian-tech-enthusiast/libcheckpoint/actions/workflows/unit-tests.yml) |

A C library that lets a long calculation go on after a stop. The calculation
consists of parts that don't depend on each other, such as 200 simulations or
10,000 files. The library writes each finished part to a file at once. After a
power failure, a restart or a crash, the program starts again, and only the
parts that were running are lost.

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
- **The first lines aren't comma-separated values:** they are `name: text`.
- **It needs a system with POSIX's `rename()`,** such as Linux or macOS. The C
  standard leaves open what `rename()` does when there is a file with the new
  name. It also needs `flock()`, which isn't part of POSIX, but Linux, macOS and
  the BSDs have it.

## Requirements

You need a C compiler, such as `gcc` or `clang`. These libraries come first:

| Library | Version | What it does here |
|---|---|---|
| [liballocator](https://github.com/adrian-tech-enthusiast/liballocator#installation) | [2.3.0](https://github.com/adrian-tech-enthusiast/liballocator/releases/tag/v2.3.0) or later | gives the memory, and lets your program replace where it comes from |
| [libstr](https://github.com/adrian-tech-enthusiast/libstr#installation) | [5.1.0](https://github.com/adrian-tech-enthusiast/libstr/releases/tag/v5.1.0) or later | reads the number of a part, puts the first lines together, and shortens a text for a message |
| [liblogger](https://github.com/adrian-tech-enthusiast/liblogger#installation) | [2.0.0](https://github.com/adrian-tech-enthusiast/liblogger/releases/tag/v2.0.0) or later | gets the reason when a function fails |
| [libfile](https://github.com/adrian-tech-enthusiast/libfile#installation) | [3.1.1](https://github.com/adrian-tech-enthusiast/libfile/releases/tag/v3.1.1) or later | gives a new file its name when it is complete, and reads, opens, locks, closes and deletes it |
| [libcsv](https://github.com/adrian-tech-enthusiast/libcsv#installation) | [2.0.0](https://github.com/adrian-tech-enthusiast/libcsv/releases/tag/v2.0.0) or later | writes and reads the cells of a part |

The tests also need libtest and libprng.

## Installation

The newest version is on the
[releases page](https://github.com/adrian-tech-enthusiast/libcheckpoint/releases).
Install the libraries above first. These commands then install version 1.1.1:

1. Download the library and its header:

   ```bash
   VERSION=v1.1.1
   sudo curl -fL https://raw.githubusercontent.com/adrian-tech-enthusiast/libcheckpoint/$VERSION/include/checkpoint.h -o /usr/local/include/checkpoint.h
   sudo curl -fL https://github.com/adrian-tech-enthusiast/libcheckpoint/releases/download/$VERSION/libcheckpoint.so -o /usr/local/lib/libcheckpoint.so
   ```

2. Tell the system where the library is. The second command prints the path
   when it is found:

   ```bash
   sudo ldconfig
   ldconfig -p | grep libcheckpoint.so
   ```

To put the library into your program instead, link `libcheckpoint.a` from the
same release, and the other libraries after it. To build the library yourself,
clone the repository, run `.github/build.sh`, and then
`sudo .github/build.sh install`, which writes to `/usr/local`, or to the folder
in `PREFIX`.

## Usage

### Example

It adds up 1/n² for the first eight million numbers, in eight parts. For all
numbers, the sum would be π²/6, or 1.644934067. To show a stop, the first call
of `add_up()` ends after three parts. The second one finds them in the file, and
calculates only the other five:

```c
#include <stdio.h>
#include <stdlib.h>
#include <checkpoint.h>

#define PART_COUNT 8
#define NUMBERS_PER_PART 1000000

// The library calls it for each part that is in the file.
static int take_sum(size_t part, const char *const *cells, size_t cell_count, void *context) {
  double *sums = context;
  char *end = NULL;
  if (cell_count != 1) {
    return 1;
  }
  sums[part] = strtod(cells[0], &end);
  return (*end == '\0') ? 0 : 1;
}

static double calculate_sum(size_t part) {
  double sum = 0.0;
  for (size_t i = NUMBERS_PER_PART; i > 0; i--) {
    double number = (double)(part * NUMBERS_PER_PART + i);
    sum += 1.0 / (number * number);
  }
  return sum;
}

static int add_up(size_t most_parts) {
  // Everything that the results depend on stands in the file.
  const struct checkpoint_value values[] = {{"formula", "1/(n*n)"}, {"numbers per part", "1000000"}};
  const struct checkpoint_run run = {.path = "sums.txt", .values = values, .value_count = 2, .part_count = PART_COUNT, .max_cell_count = 1};
  double sums[PART_COUNT] = {0.0};

  // Is there a file from before?
  size_t finished_count = 0;
  enum checkpoint_status status = checkpoint_count(run.path, &finished_count);
  struct checkpoint *checkpoint = NULL;
  if (status == CHECKPOINT_NONE) {
    checkpoint = checkpoint_create(&run);
  } else if (status == CHECKPOINT_STOPPED) {
    printf("Going on with %zu finished parts.\n", finished_count);
    checkpoint = checkpoint_resume(&run, take_sum, sums);
  }
  if (checkpoint == NULL) {
    fprintf(stderr, "Cannot use the file '%s'.\n", run.path);
    return 1;
  }

  // Calculate what is missing, and add each part as soon as it is there.
  size_t calculated_count = 0;
  for (size_t part = 0; part < PART_COUNT && calculated_count < most_parts; part++) {
    if (checkpoint_has_part(checkpoint, part) == 0) {
      char number[40];
      sums[part] = calculate_sum(part);
      snprintf(number, sizeof(number), "%.17g", sums[part]);
      const char *const cells[] = {number};
      if (checkpoint_add(checkpoint, part, cells, 1) != 0) {
        fprintf(stderr, "Cannot write to '%s'.\n", run.path);
      }
      calculated_count++;
    }
  }
  printf("Calculated %zu parts.\n", calculated_count);

  // A run that isn't complete goes on later.
  if (finished_count + calculated_count < PART_COUNT) {
    return checkpoint_close(checkpoint);
  }

  // The file goes only when all results are safe, here on the screen.
  double total = 0.0;
  for (size_t part = PART_COUNT; part > 0; part--) {
    total += sums[part - 1];
  }
  printf("The sum is %.9f.\n", total);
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
- **A number comes back with the same bits** when it is written with 17 digits,
  `%.17g`, or with `%a`. In a program that sets a language with `setlocale()`,
  both use the point or the comma of that language. The functions
  `st_write_double()` and `st_parse_double()` of
  [libstr](https://github.com/adrian-tech-enthusiast/libstr) always use a point.
- **Several threads can calculate,** but one at a time may call
  `checkpoint_add()`. Put it into a critical section.
- **Some network drives have no locks.** The run goes on there, and a warning says
  so to liblogger. Two programs with the same file aren't noticed, and write over
  each other's parts. The next start mostly refuses the file then, so make sure
  that the first program has ended.
- **A part that couldn't be written is given all the same:** the program has its
  result, and only the file misses it. So a run can be finished on a full disk.
  `checkpoint_close()` returns 1 then, because the next start would calculate that
  part again.
- **A run without a part leaves no file:** `checkpoint_close()` deletes it, because
  there is nothing to go on with.
- **After `fork()`,** the child has the open file too. Nobody else gets it before
  both have closed it or ended.
- **A power failure** can lose the parts of the last half minute or so: they are
  with the system by then, but not yet on the disk. They are calculated again.
  Some file systems leave zero bytes in their place, and the library knows that.
- **The whole file is read into the memory** when the run goes on.

### Compiling

Save an example as `my_program.c`, and link it with the libraries:

```bash
gcc -o my_program my_program.c -lcheckpoint -lcsv -lfile -lstr -llogger -lallocator
```

## API

Each function is described in [`include/checkpoint.h`](include/checkpoint.h).

| Function | What it does |
|---|---|
| `enum checkpoint_status checkpoint_count(const char *path, size_t *part_count_out)` | Tells whether a run was stopped, and how many parts its file has: `CHECKPOINT_NONE`, `CHECKPOINT_STOPPED`, or `CHECKPOINT_FAILURE` when the file can't be read and written. |
| `struct checkpoint *checkpoint_create(const struct checkpoint_run *run)` | Starts the file of a new run; NULL on failure, also when there is a file already. |
| `struct checkpoint *checkpoint_overwrite(const struct checkpoint_run *run)` | Starts the file of a new run, in the place of an earlier one; NULL on failure, also when another program has the file. |
| `struct checkpoint *checkpoint_resume(const struct checkpoint_run *run, checkpoint_taker taker, void *context)` | Goes on with the file of a run that was stopped, and gives each part to `taker`; NULL when the file is of another run, is in use, or can't be read and written. |
| `int checkpoint_has_part(const struct checkpoint *checkpoint, size_t part)` | Tells whether a part was in the file, or was given to `checkpoint_add()`: 1 or 0. |
| `int checkpoint_add(struct checkpoint *checkpoint, size_t part, const char *const *cells, size_t cell_count)` | Adds a finished part; 0 when it is in the file. |
| `int checkpoint_close(struct checkpoint *checkpoint)` | Closes the file and keeps it, so that the run can go on; 0 when every part is in it. |
| `int checkpoint_finish(struct checkpoint *checkpoint)` | Closes and deletes the file of a complete run; 0 on success, and 1 when parts are missing, which keeps the file. |

`struct checkpoint_run` has the path of the file, the values that the results
depend on, the number of parts, and the most cells of a part. `struct
checkpoint_value` is a name and a text. `struct checkpoint` is opaque.

## License

[GNU General Public License v3.0](LICENSE).

## Contact

Mr. Adrián Morelos, <adrian.tech.enthusiast@gmail.com>
