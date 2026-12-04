## README

### Brief
My experiment of a more expression-oriented, terse, and dynamic scripting language. Written in C23 with extensions dialect and might be used by myself if it matures enough.

### Requirements
 - Recent Clang / GCC compiler version
 - CMake 3.31
 - Ninja build tool (CMake presets need this)

### Documentation
 - [Code Architecture](/docs/ARCHITECTURE.md)
 - [Spec](/docs/spec.md)

### To Do's
 1. Quality of Life:
    - Add GC support for closures & marking old objects' young children! **TODO 2**
    - Add default arguments for user-defined functions. **TODO 3**
    - Add string indexing.
    - Add `dbg` expression.
    - Add `Console` object with static methods:
      - `readln(prompt?)` that takes a prompt string or `nil` for none.
      - `printf(fmt, ...)` with format specifiers.
    - Add `File` API.
    - Add `Timer` object with static native methods.
      - `setPrecision(unit: char)`: `s` for seconds, `m` for milliseconds.
    - Add `Process` object with static native methods:
      - `getArg(n)`: if `n >= 0 && c <= argc`: a new string is returned, but otherwise `nil`!
 2. Misc. Improvements...
    - Add `ARCHITECTURE.md`. **TODO 1**
    - Add unit test support.
    - Test Richards benchmark.
 3. Quality of Life 2:
    - Improve parser errors.
    - Improve BCC errors.
    - Create an LSP??

### Other Notes
The first few commits are larger since I forgot to create the repo initially & I had to compensate with retroactive commits. No AI was used.
