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
    - Add capability to construct and save native traits. Then pass traits via IDs to native objects. **TODO**
      - Fix context to track builtins and fix `nl_context_get_builtin_trait(<builtin_trait_id_enum>) -> int32_t <proto_obj_id*>`
    - Expand `stdlib`. **TODO 1**
    - Add default arguments for user-defined functions. **TODO 3**
    - Add `dbg` expression. **TODO 4**
 2. Misc. Improvements...
    - Add unit test support...
    - Update living specification...
 3. Quality of Life 2:
    - Improve parser errors.
    - Improve BCC errors.
    - Create an LSP??

### Other Notes
The first few commits are larger since I forgot to create the repo initially & I had to compensate with retroactive commits. No AI was used.
