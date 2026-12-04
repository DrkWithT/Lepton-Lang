## Code Architecture

### Brief
This document explains the structure of _Lepton_'s de facto implementation for all maintainers.

### Changelog
 - `0.0.1`: Initial summaries of files under `v0.2.2`

### Subsystems
 - Common Utilities
 - Frontend
 - Bytecode Compiler
 - Runtime
    - Code
    - GC
    - Object System
    - Types
    - VM

### Common Utilities

#### Files
 - `basics.h`: Defines utility macros. Some are for allocating values or aborting the program on broken invariants.
 - `dynbuf.h`, `dynbuf.c`: Defines a generic dynamic array in C using `void*` and aligned pointers within.
 - `strs.h`, `strs.c`: Defines general-purpose string wrappers. `str` is a string view and `string` is an owning string.

### Frontend
 - `token.h`, `token.c`: Defines the token type for the lexer.
 - `lexer.h`, `lexer.c`: Defines the component which produces tokens from _Lepton_ source code.
 - `ast.h`, `ast.c`: Defines the AST types. The AST is a combination of pointers with tagged union AST nodes. The tags for the nodes index into a private table of deleter functions and help the bytecode compiler visit nodes properly.
 - `parser.h`, `parser.c`: Defines the component which produces an AST if the given _Lepton_ source is syntactically valid. This parser uses purely recursive descent.

### Bytecode Compiler
 - `bcc.h`, `bcc.c`: Defines the AST-to-bytecode converter. This component visits the AST recursively and uses the tag of each node for dispatching visitor methods. Name lookup bubbles up compile-time dictionaries to detect globals, locals, or captures / upvalues. If a semantic / compile error occurs, the compiler fails fast and returns a null-state program that is unusable.

### Runtime

#### Code
 - `bytecode.h`, `bytecode.c`: Defines types for VM execution: instructions, chunks of code and metadata for functions, and the bytecode program.

#### GC
 - `gc.h`, `gc.c`: Defines the garbage collector which does generational mark-and-sweep upon referenced entity pools of objects and closures from the VM. It scans the stack first for roots, does a full BFS to detect reachable objects, and then sweeps through a young object list initially. If the GC has not collected below a good threshold, a major sweep is done on old objects as well.

#### Object System
 - `pool.h`, `pool.c`: Defines data structures that manage large buffers of objects, strings, or closures in-place. They can create, get, or delete entities. The internal metadata for the GC includes a reachable-flag and an "age" tracking GC sweeps survived for objects.
 - `shape.h`: Defines a data type which stores layout information for objects. These are managed by ID within a shape manager component.
 - `shape_manager.h`, `shape_manager.c`: Defines a component which manages all shape entities with transitions between such shapes. Transitions are basically memoizations: These can remember layouts created before for objects when new properties are initialized in known orders.
 - `ic.h`: Defines a data structure which memoizes the results of object property lookups. It can transition between states which affect how it caches lookups, depending on how many misses allowed per stage. The miss allowance is called a "leeway" so ICs remain active longer to maintain performance.

#### Types
 - `value.h`: Defines a tagged union used as the fundamental VM value. It is no more than 8 bytes in size.
 - `table.h`, `table.c`: Defines the metatable, a hybrid data structure acting like an object with named properties and a separate, flexible array storage. These also know their shapes and parent objects (traits) as internal IDs for pointer stability.
 - `closures.h`, `closures.c`: Defines a data structure for functions which can capture variables. The bytecode chunk is referenced with a storage of upvalues. Returning closures always close their upvalues to the heap vs. VM stack only once.

#### VM
 - `context.h`, `context.c`: Defines the main interpreter state. It includes pools for entities, temporary values (stack), and additional execution state.
 - `dispatcher.h`, `dispatcher.c`: Defines the VM execution logic which runs bytecode. It is stateless itself, but calls into the VM context. Tail-call dispatch is used via the `TAILCALL` macro for performance.
