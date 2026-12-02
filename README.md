## README

### Brief
My experiment of a more expression-oriented, terse, and dynamic scripting language. Written in C23 with extensions dialect and might be used by myself if it matures enough.

### Requirements
 - Recent Clang / GCC compiler version
 - CMake 3.31
 - Ninja build tool (CMake presets need this)

### Specification (WIP)
 - [Spec](/spec.md)

### To Do's
 1. Quality of Life:
    - Add `printf` function.
    - Add string indexing.
    - Add all bitwise operators.
      - `~`, `&`, `^`, `|`, `<<`, `>>`
    - Add `dbg` expression.
    - Add character literals as small immediate integers.
      - Support lexing, parsing, etc.
    - Add `Console` object with static methods:
      - `readln(prompt?)` that takes a prompt string or `nil` for none.
      - `printf(fmt, ...)` with format specifiers.
    - Add `File` object with static methods that can query file info, read, or write text.
    - Add `Timer` object with static native methods.
      - `setPrecision(unit: char)`: `s` for seconds, `m` for milliseconds.
    - Add `Process` object with static native methods:
      - `getArg(n)`: if `n >= 0 && c <= argc`: a new string is returned, but otherwise `nil`!
 2. VM Improvements...
    - Test object bubble sorting, and then Richards benchmarks.
    - Add GC for objects and closures.
 3. Add stdlib??

### Other Notes
The first few commits are larger since I forgot to create the repo initially & I had to compensate with retroactive commits. No AI was used.
