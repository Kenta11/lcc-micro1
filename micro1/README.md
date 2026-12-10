# C compiler for MICRO-1

A port of [lcc](https://github.com/drh/lcc) 4.2 to the MICRO-1 machine.
The generated programs use only the instructions of the standard microprogram.
The code generator is [src/micro1.c](../src/micro1.c). It walks the trees of lcc itself and does not use `lburg`.

## Build

You need `make`, a C compiler, `yacc` and [rm1asm](https://github.com/Kenta11/rm1asm).

```console
$ cd micro1
$ make
```

Making a program also needs the C library [micro1-libc](https://github.com/Kenta11/micro1-libc),
which has the startup code as well as the headers and functions.

## Install

```console
$ make install PREFIX=$HOME/.local
```

`PREFIX` is `$HOME/.local` by default.

| Directory                 | Contents                              |
| ------------------------- | ------------------------------------- |
| `PREFIX/bin`              | `m1cc`, `m1ld`                        |
| `PREFIX/lib/lcc/micro1`   | compiler, its headers and routines    |
| `PREFIX/lib/micro1`       | C library, `include/` and `lib/`      |

`m1cc` looks for these relative to its own location (through `/proc/self/exe`, so it runs on Linux).
`--sysroot=DIR` takes the C library from `DIR/include` and `DIR/lib` instead.

## Compile and run

```console
$ cat hello.c
#include <stdio.h>

int main(void)
{
    puts("hello, world");
    return 0;
}
$ m1cc -o hello.b hello.c
$ m1sim
   *** MICRO-1 SIMULATOR (C-Ver. 1.0e) [Dec 10 2026] ***

>> load
LOAD
  FILE NAME=?hello.b
  LOADING 'hello.b'
 LOADED TO MM
>> load
LOAD
  FILE NAME=?MICROONE.O
  LOADING 'MICROONE.O'
 LOADED TO CM
>> change
CHANGE
  DEVICE ?pc
    PC:0000->200
  DEVICE ?.
>> run
RUN
 CMAR=?101
 MAX STEP=?10000
 Running
 CPU HALTED !
  1963 STEPS USED
>> end
>>   MICRO-1 TERMINATED
$ cat MSIM.LPT
hello, world
```

## Assembly

`m1ld` links `.s` files, so assembly and C can be mixed on one command line.

```console
$ m1cc -o kernel.b main.c start.s
```

`m1ld` links the files, decides the length of branches and expands the pseudo-instructions.
It then writes one source file with every address resolved, and `rm1asm` turns it into machine code.
`rm1asm` is searched in `PATH`, or taken from the environment variable `M1ASM`. `m1ld -S file` keeps the source.
All other instructions are passed to `rm1asm` as they are, so its syntax applies.

* A label ends with `:` and may be followed by an instruction on the same line. `;` starts a comment.
  Labels may contain `_` and `$`, which `rm1asm` does not accept, because they are replaced by addresses.
* `L`, `ST`, `LA`, `BDIS`, `BI` and `BSR` take a label or `*+n`, and must be within -128 to 127 words.
* `B` and `Bcc` take a label or `*+n`. A label that is too far is handled by a long form, which uses R1.
* `DC` takes a number (`X"1F`, `O"17`, `B"101`, a two-character constant such as `' A`) or a label with an optional `+n` or `-n`. `DS n` reserves n words.
* `.global name` exports a label, `.code` and `.data` select the section.
* `LDI r,expr`, `CALL label` and `JMP label` are pseudo-instructions that expand to several words.
* `-lib` makes the following files library files, linked only when needed. `-libdir dir` adds every `.s` file in `dir` as one.
* There is no `ORG`. Code is placed from `0200` (`-start hex` changes it), then data.
* `-m file` writes a map. Each line is an address, a name and `g` for a global or `l` for a local.
  `-sym map` makes the globals of such a map available as absolute symbols, so that a program can be linked against a program built earlier.

## Language

C89, except for the following.

| Type                                | Size                  |
| ----------------------------------- | --------------------- |
| `char`, `short`, `int`, pointers    | 1 word (16 bits)      |
| `long`                              | 2 words, low word first |
| `float`, `double`, `long double`    | not supported         |

* `CHAR_BIT` is 16, and `sizeof` counts words. A string uses one word per character.
* `char` is signed.
* There is no `long long`.

## Library

The compiler provides `stdarg.h`, `stddef.h`, `limits.h` and the routines it calls by itself, for division and `long`.
The rest of the standard library comes from micro1-libc.

## Memory and calling convention

```
0000 - 01FF   not used by programs
0200 -        code, then data, then heap
     - FFFF   stack, growing downward
```

| Register | Use                                                     |
| -------- | ------------------------------------------------------- |
| R0       | return value, low word of a `long`                      |
| R1       | return address on entry                                 |
| R2       | call target, high word of a returned `long`             |
| R3       | stack pointer                                           |

No register is preserved across a call.

A function frame holds, from the bottom, the outgoing arguments, the locals and the return address.
Arguments are passed on the stack. The first argument is at `0(3)` on entry.

The stack pointer is a register of its own. `BSR`, `RET`, `PUSH` and `POP` are not used.
There is no check for stack overflow.

## Test

The tests need micro1-libc built. `LIBC` gives its directory, next to this repository by default.
`M1SIM` and `MICROONE` give the paths of the simulator and the assembled microprogram.

```console
$ M1SIM=path/to/m1sim MICROONE=path/to/MICROONE.O make check
$ M1SIM=path/to/m1sim MICROONE=path/to/MICROONE.O python3 test/fuzz.py 0 200
```

`test/fuzz.py` takes the first seed and the number of programs. It compiles random programs
and compares their output with values computed on the host.
Even seeds use 16-bit types only, odd seeds mix in `long`.

## License

lcc is distributed under the terms in [CPYRIGHT](../CPYRIGHT), and so is this derived work.
