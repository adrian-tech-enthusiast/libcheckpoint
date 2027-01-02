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
- **One call goes on or begins:** `checkpoint_open()` takes the file of the run when there is one,
  gives your program the parts that it has, and starts a new file otherwise.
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
- **Several threads can add their parts:** each line comes whole, and your program needs no lock for
  it.
- **A person can read the file:**

  ```text
  seed: 7
  input: measurements.txt
  3,0.25,yes
  0,0.5,no
  ```

- **Each answer can be told apart:** a call gives a status, and a `struct checkpoint_error` with the
  kind of the refusal, the line of the file, the number of the system and the reason. The library
  prints and logs nothing. `checkpoint_error_text()` gives a sentence for your log, such as
  `cannot go on with 'sums.txt': its line 5 has a part for the second time.`
- **No lock is missing in silence:** some network drives give no locks. A run says in its field
  `lock` whether it is refused there or goes on without one.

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
| [liballocator](https://github.com/adrian-tech-enthusiast/liballocator#installation) | [4.2.2](https://github.com/adrian-tech-enthusiast/liballocator/releases/tag/v4.2.2) or later | gives the memory, and lets your program replace where it comes from |
| [libstr](https://github.com/adrian-tech-enthusiast/libstr#installation) | [6.6.0](https://github.com/adrian-tech-enthusiast/libstr/releases/tag/v6.6.0) or later | reads and writes the number of a part, puts the first lines together, and shortens a text for a sentence |
| [libfile](https://github.com/adrian-tech-enthusiast/libfile#installation) | [4.4.0](https://github.com/adrian-tech-enthusiast/libfile/releases/tag/v4.4.0) or later | gives a new file its name when it is complete, and opens, locks, reads, cuts, closes and deletes it |
| [libcsv](https://github.com/adrian-tech-enthusiast/libcsv#installation) | [5.1.1](https://github.com/adrian-tech-enthusiast/libcsv/releases/tag/v5.1.1) or later | writes and reads the cells of a part |

The build also needs these three. `.github/build.sh` fetches them. A program that uses libcheckpoint
doesn't need them:

| Library | Version | What it does here |
|---|---|---|
| [libnum](https://github.com/adrian-tech-enthusiast/libnum#installation) | [2.2.0](https://github.com/adrian-tech-enthusiast/libnum/releases/tag/v2.2.0) or later | is only a header, and the libraries above need it |
| [libutf8](https://github.com/adrian-tech-enthusiast/libutf8#installation) | [1.1.1](https://github.com/adrian-tech-enthusiast/libutf8/releases/tag/v1.1.1) or later | is only a header, and finds where the shown end of a long path begins |
| [libstatemachine](https://github.com/adrian-tech-enthusiast/libstatemachine#installation) | [3.0.0](https://github.com/adrian-tech-enthusiast/libstatemachine/releases/tag/v3.0.0) or later | is compiled into libcsv, which reads its text with it |

Only the tests need [libtest](https://github.com/adrian-tech-enthusiast/libtest) and
[libprng](https://github.com/adrian-tech-enthusiast/libprng), and `.github/build.sh` fetches them.

## Installation

The newest version is on the
[releases page](https://github.com/adrian-tech-enthusiast/libcheckpoint/releases).
Install the libraries above first. These commands then install version 4.1.0:

1. Download the library and its headers:

   ```bash
   VERSION=v4.1.0
   sudo curl -fL https://github.com/adrian-tech-enthusiast/libcheckpoint/releases/download/$VERSION/libcheckpoint.so.4 -o /usr/local/lib/libcheckpoint.so.4
   sudo ln -sf libcheckpoint.so.4 /usr/local/lib/libcheckpoint.so
   for header in checkpoint checkpoint_parts checkpoint_run checkpoint_status_codes; do
     sudo curl -fL https://raw.githubusercontent.com/adrian-tech-enthusiast/libcheckpoint/$VERSION/include/$header.h -o /usr/local/include/$header.h
   done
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
gcc -o my_program my_program.c libcheckpoint.a libcsv.a libfile.a libstr.a liballocator.a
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

#define RUN_PATH "sums.txt"
#define PART_COUNT 8
#define NUMBERS_PER_PART 1000000

// Say why a call was refused. The library itself prints nothing.
static void print_error(const struct checkpoint_error *error) {
  char text[CHECKPOINT_ERROR_TEXT_SIZE];
  checkpoint_error_text(error, RUN_PATH, text);
  fprintf(stderr, "Error: %s\n", text);
}

// The library calls it for each part that is in the file.
static enum checkpoint_status take_sum(size_t part, const char *const *cells, size_t cell_count, void *context) {
  double *sums = context;
  return checkpoint_read_doubles(cells, cell_count, &sums[part], 1);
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
  struct checkpoint_error error;
  if (checkpoint_add_doubles(checkpoint, part, &sum, 1, &error) != CHECKPOINT_OK) {
    print_error(&error);
  }
}

// Calculate the parts that are missing, but only the first most_parts of them. It gives the
// number of those that are missing afterwards through remaining_count_out. On a refusal, the
// reason is printed here, and the count is what checkpoint_find_missing_parts() left behind.
static enum checkpoint_status calculate_parts(struct checkpoint *checkpoint, size_t most_parts, double *sums, size_t *remaining_count_out) {
  size_t parts[PART_COUNT];
  size_t missing_count = 0;
  enum checkpoint_status status = checkpoint_find_missing_parts(checkpoint, parts, PART_COUNT, &missing_count);
  if (status != CHECKPOINT_OK) {
    // This call gives no struct checkpoint_error, so the sentence of the status is the reason.
    const char *reason = checkpoint_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    *remaining_count_out = missing_count;
    return status;
  }

  // Several threads can do this loop together: one part at a time is written.
  size_t count = (missing_count < most_parts) ? missing_count : most_parts;
  for (size_t i = 0; i < count; i++) {
    size_t part = parts[i];
    sums[part] = calculate_sum(part);
    add_sum(checkpoint, part, sums[part]);
  }
  printf("Calculated %zu parts.\n", count);
  *remaining_count_out = missing_count - count;
  return CHECKPOINT_OK;
}

static void print_total(const double *sums) {
  double total = 0.0;
  for (size_t part = PART_COUNT; part > 0; part--) {
    total += sums[part - 1];
  }
  printf("The sum is %.9f.\n", total);
}

// Calculate at most this number of parts. When they are the last ones, print the sum.
static enum checkpoint_status add_up(size_t most_parts, struct checkpoint_error *error) {
  // Everything that the results depend on stands in the file.
  const struct checkpoint_value values[] = {{"formula", "1/(n*n)"}, {"numbers per part", "1000000"}};
  const struct checkpoint_run run = {
    .path = RUN_PATH,
    .values = values,
    .value_count = 2,
    .part_count = PART_COUNT,
    .max_cell_count = 1,
    .lock = CHECKPOINT_LOCK_NEEDED,
  };
  double sums[PART_COUNT] = {0.0};

  // Go on with the file of a run that was stopped, or begin a new one.
  struct checkpoint *checkpoint = checkpoint_open(&run, take_sum, sums, error);
  if (checkpoint == NULL) {
    print_error(error);
    return error->status;
  }
  size_t remaining_count = 0;
  enum checkpoint_status status = calculate_parts(checkpoint, most_parts, sums, &remaining_count);
  if (status != CHECKPOINT_OK || remaining_count > 0) {
    // The run isn't complete, or the missing parts couldn't be listed: keep the file for a
    // later run, and give the first status that isn't CHECKPOINT_OK.
    enum checkpoint_status close_status = checkpoint_close(&checkpoint, error);
    if (status != CHECKPOINT_OK) {
      return status;
    }
    if (close_status != CHECKPOINT_OK) {
      print_error(error);
    }
    return close_status;
  }

  // The file goes only when all results are safe, here on the screen.
  print_total(sums);
  enum checkpoint_status finish_status = checkpoint_finish(&checkpoint, error);
  if (finish_status != CHECKPOINT_OK) {
    print_error(error);
  }
  return finish_status;
}

int main(void) {
  struct checkpoint_error error;
  if (add_up(3, &error) != CHECKPOINT_OK) {
    return EXIT_FAILURE;
  }
  if (add_up(PART_COUNT, &error) != CHECKPOINT_OK) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
```

It prints:

```text
Calculated 3 parts.
Calculated 5 parts.
The sum is 1.644933942.
```

### What to know

- **`checkpoint_open()` never replaces a file.** A program that asks its user what to do with a run
  that was stopped calls `checkpoint_count()` first, and then `checkpoint_resume()`, or
  `checkpoint_overwrite()` to begin again.
- **Name everything that the results depend on:** the settings, the seed, the
  version of the program. The library can only refuse a run whose values are
  different. A long one, such as an input file, is given as its checksum.
- **A number comes back with the same bits** when `checkpoint_add_doubles()` writes it and
  `checkpoint_read_doubles()` reads it, as in the example. NaN and an infinity are refused. A part
  with texts and numbers is written with `checkpoint_part_start()` and the calls behind it, and
  `str_parse_double()` of [libstr](https://github.com/adrian-tech-enthusiast/libstr) reads its
  numbers.
- **Several threads can calculate and add parts.** `checkpoint_find_missing_parts()` gives the list
  of what is left, so each thread gets its own parts from it. `checkpoint_add()` needs no lock of
  your program, and neither does `checkpoint_has_part()`. Only the calls that open the run, close it
  or finish it need it alone.
- **Some network drives have no locks.** With `CHECKPOINT_LOCK_NEEDED`, a run is refused there. With
  `CHECKPOINT_LOCK_OPTIONAL`, it goes on, but two programs with the same file aren't noticed, and
  write over each other's parts. The next start mostly refuses the file then. To warn your user, ask
  with the first value, log the sentence of `CHECKPOINT_NO_LOCKS`, and call again with the second.
- **`checkpoint_add()` has three answers:** the part is in the file (`CHECKPOINT_OK`), it is given
  but not in the file (`CHECKPOINT_WRITE_FAILED`), or it is refused (`CHECKPOINT_BAD_ARGUMENT`). A
  refused part, such as one with a line break in a cell, doesn't count, and the run is never
  complete without it.
- **A part that couldn't be written is given all the same:** the program has its result, and only
  the file misses it. No later part is written either, also when there is room again, and each call
  gives the first reason once more. So a run can be finished on a full disk. `checkpoint_close()`
  gives that reason too, because the next start would calculate those parts again.
- **A run without a part leaves no file:** `checkpoint_close()` deletes it, because there is nothing
  to go on with.
- **The path has to lead to the run's file until its end.** `checkpoint_close()` and
  `checkpoint_finish()` give `CHECKPOINT_REPLACED` when somebody has deleted, moved or replaced the
  file, and leave alone what stands there, such as the file of another run. So a program with a
  relative path doesn't change its folder meanwhile.
- **A symbolic link:** when the path is one, `checkpoint_finish()` deletes the link, and the file
  behind it stays.
- **After `fork()`,** the child has the open file too. Nobody else gets it before
  both have closed it or ended.
- **A power failure** can also take the parts of the last half minute: the system has them by then,
  but mostly not yet the disk. They are calculated again. Some file systems leave zero bytes in
  their place. Behind the last line, the library cuts them off. Before a later line, they make the
  file a wrong one, and it is refused.
- **The whole file is read into the memory** when the run goes on. A pipe or a device is refused.

### Compiling

Save the example as `my_program.c`, and link it with the libraries:

```bash
gcc -o my_program my_program.c -lcheckpoint -lcsv -lfile -lstr -lallocator
```

## API

[`checkpoint.h`](include/checkpoint.h) includes the other three headers, where each function is
described. Each call that can be refused takes a `struct checkpoint_error` as its last argument,
which may be NULL.

| Function | What it does |
|---|---|
| **[`checkpoint_run.h`](include/checkpoint_run.h)** | |
| `struct checkpoint* checkpoint_open(run, take_part, context, error)` | Goes on with the file of a run that was stopped, as `checkpoint_resume()` does, or starts a new one when there is none; NULL when it is refused. |
| `enum checkpoint_count_status checkpoint_count(path, part_count_out, error)` | Tells whether a run was stopped, and how many parts its file has: `CHECKPOINT_NO_FILE`, `CHECKPOINT_STOPPED_RUN`, or `CHECKPOINT_COUNT_FAILED` when the file can't be read and written. |
| `struct checkpoint* checkpoint_create(run, error)` | Starts the file of a new run; NULL when it is refused, also when there is a file already. |
| `struct checkpoint* checkpoint_overwrite(run, error)` | Starts the file of a new run, in the place of an earlier one; NULL when it is refused, also when another program has the file. |
| `struct checkpoint* checkpoint_resume(run, take_part, context, error)` | Goes on with the file of a run that was stopped, and gives each part to `take_part`; NULL when the file is of another run, is in use, or can't be read and written. |
| `enum checkpoint_status checkpoint_close(&checkpoint, error)` | Closes the file and keeps it, so that the run can go on; a file without a part is deleted. `CHECKPOINT_OK` when every part that was given is in the file. |
| `enum checkpoint_status checkpoint_finish(&checkpoint, error)` | Closes and deletes the file of a complete run. With parts missing, it does what `checkpoint_close()` does, and gives `CHECKPOINT_INCOMPLETE`. |
| **[`checkpoint_parts.h`](include/checkpoint_parts.h)** | |
| `bool checkpoint_has_part(checkpoint, part)` | Tells whether a part was in the file, or was given to `checkpoint_add()`. |
| `enum checkpoint_status checkpoint_find_missing_parts(checkpoint, parts_out, room, part_count_out)` | Lists the parts that aren't given yet; `CHECKPOINT_NO_ROOM` when the array is too small for them. |
| `enum checkpoint_status checkpoint_add(checkpoint, part, cells, cell_count, error)` | Adds a finished part whose cells are texts already. |
| `enum checkpoint_status checkpoint_add_doubles(checkpoint, part, values, value_count, error)` | Adds a finished part that has numbers alone. |
| `enum checkpoint_status checkpoint_read_doubles(cells, cell_count, values_out, value_count)` | Reads the cells of such a part, for the function that takes the parts of a file. |
| `struct checkpoint_part checkpoint_part_start(checkpoint, number)` | Starts a finished part whose cells follow one by one. |
| `void checkpoint_part_add_text(&part, text)` | Adds a cell with a text. |
| `void checkpoint_part_add_size(&part, number)` | Adds a cell with a count. |
| `void checkpoint_part_add_double(&part, value)` | Adds a cell with a number that comes back with the same bits. |
| `enum checkpoint_status checkpoint_part_finish(&part, error)` | Adds the part to the run, and says how all of its calls went. |
| **[`checkpoint_status_codes.h`](include/checkpoint_status_codes.h)** | |
| `const char* checkpoint_status_text(status)` | Gives a sentence for a status. |
| `void checkpoint_error_text(error, path, text_out)` | Writes the whole sentence of an error, with the path and the line, into `CHECKPOINT_ERROR_TEXT_SIZE` bytes. |

`struct checkpoint_run` has the path of the file, the values that the results depend on, the number
of parts, the most cells of a part, and whether the run needs a lock. `struct checkpoint_value` is a
name and a text. `struct checkpoint` is opaque.

## How it is built

Each file of `src/` is one part, and each one calls only those above it. All but the last four are
for the library itself:

| File | What it does |
|---|---|
| `status_codes.c` | has a sentence for each status |
| `error.c` | fills the error of a caller, and writes its sentence with the end of the path |
| `run_values.c` | checks what the caller says about a run, writes its values as the first lines of the file, and compares them with those of an earlier file |
| `run_file.c` | has the file of a run: starts it, opens it so that no other program has it, reads its complete lines, and cuts off the piece behind them |
| `parts.c` | has the line of a part: checks its cells, writes it, reads it again, and counts the lines. It knows nothing about the run |
| `open_run.c` | has the open run: its memory, which parts it has, how those of the file are read, and how a new one comes into it. Only this file marks a part as given |
| `part_cells.c` | collects the cells of one part, whatever they are, and adds the part when it is complete |
| `part_numbers.c` | writes and reads a part that has numbers alone |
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

## Upgrading

[UPGRADING.md](UPGRADING.md) says what a program has to change for each new major version.

## Contributing

Bug reports and pull requests are welcome.

1. Fork the repository, and create a branch for your change.
2. Make the change with a test for it, and run `.github/build.sh`, which builds the library and runs
   the tests.
3. Open a pull request that says what you changed and why.

What you send in comes under Apache-2.0 too, as section 5 of the license says.

## License

[Apache License 2.0](LICENSE), from version 3.1.0 on. You may use, change and pass on the library,
also in a program that is closed or sold. The license, the copyright lines and [NOTICE](NOTICE) have
to stay with it, and a file that you change has to say so. The versions before stay under the GNU
General Public License v3.0.

To credit the library, name it with its author and its address:

> libcheckpoint by Adrián Morelos,
> https://github.com/adrian-tech-enthusiast/libcheckpoint

[CITATION.cff](CITATION.cff) has the same for a program that writes a list of references.

## Contact

Mr. Adrián Morelos, <adrian.tech.enthusiast@gmail.com>
