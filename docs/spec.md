## Lepton Specification

### Author
 - DrkWithT (github)

### Changelog
 - `0.0.1`: Initial specification drafted.
 - `0.1.0`: Elaborated descriptions of boolean, integer, and string types and their representations.
 - `0.2.0`: Update grammar rules for bitwise expressions.
 - `0.3.0`: Add descriptions of process, string handling, and console APIs for the stdlib. The `def` and `expr-stmt` syntaxes are now described too.
 - `0.4.0`: Add descriptions for initial `Fmt` object which handles string manipulation.
 - `0.5.0`: Revamp file I/O API descriptions for stdlib.

### Contents
 1. [Introduction](#introduction)
 2. [Conventions](#conventions)
 3. [Types](#types)
 4. [Grammar](#grammar)
 5. [Expressions](#expressions)
 6. [Statements](#statements)
 7. [Standard Library](#standard-library)

### Introduction

Many mainstream dynamic scripting languages tend to become bloated in feature creep, not very performant, full of footguns, or clunky in syntax. Sometimes their implementations are not very lightweight.

Enter _Lepton_. It is a lightweight, dynamic-typed, expression oriented language inspired by Lisp, JavaScript, and C which aims to fulfill a lightweight, performant, and relatively clean syntactical niche for dynamic languages.

_Neu_ is the de-facto implementation. Both it and this specification are subject to change.

### Conventions

#### Terms

Metatable: A hybrid structure with an immutable set of named properties and a flexible buffer of values to index.

Prototype: A inherited parent of an object metatable.

Trait: Interchangeable term for a prototype object.

#### Requirements

"must" means that the implementation follows this spec for the feature or behavior.

"should" is a suggestion for implementation behavior.

"implementation defined" means that a native program that interprets a _Lepton_ program can have custom behavior.

### Types

Nil: A placeholder type with no usable value. Operators such as [nullish ?](#) and [coalescing ??](#) exist for handling this value.

Boolean: A primitive type that only contains `true` or `false`.

Char: A primitive type that is a 8-bit unsigned integer mainly to hold ASCII symbols. Char literals are syntactically desugared to small integer values.

Number: A primitive type that can be a 32-bit signed integer or single-precision float.
- Integers can be represented in decimal, hexadecimal, or binary representations.
   - An encoding error in a literal for being too long or too large in numeric value & base must be `0`.

String: A primitive type that stores an immutable buffer of ASCII characters.
- Strings can be escaped using `\x<Hex><Hex>` escapes for ASCII characters or with whitespaces like `\t`, `\r`, `\n`, `\v`.

Metatable: A heap-managed type that maps names to values as properties while holding separate indexable entries from `0` to `UINT16_MAX` maximum. Unlike Python dictionaries or JavaScript objects, property layout is immutable after initialization.

Similar to JavaScript, metatables allow singular inheritance of prototype objects which tend to provide methods or inherited properties. The resulting chain of prototypes is called the trait chain. Lookup of named properties bubbles up the chain until a first match is found. Otherwise, the lookup must be a fatal error.

Indexed values, however, have growable storage. Acessing an item out of bounds with an unsigned number must re-allocate the storage to N items. Negative indexing must be a fatal error.

Arrays and Objects also exist in the syntax but are syntactic sugar over metatables. Despite named property groups being immutable, this can be circumvented via [Shape Punning](#shape-punning) to create objects dynamically.

### Grammar

#### Misc.
```bnf
DIGIT ::= "0" | "1" | "2" | "3" | "4" | "5" | "6" | "7" | "8" | "9"
HEX-DIGIT ::= <DIGIT> | "A" | "B" | "C" | "D" | "E" | "F"
QUOTE_1 ::= "'"
QUOTE_2 ::= "\""
SP = " "
<letter> ::= <printable ASCII> | "\\" ("x" <HEX-DIGIT>{2} | SP | "t" | "r" | "n" | "v")
<identifier> ::= <fulfills regex "\w(\w | \d)+">
<int> ::= DIGIT+
<number> ::= DIGIT+ "." DIGIT*
<string> ::= QUOTE_1 <not QUOTE_1> QUOTE_1 | QUOTE_2 <not QUOTE_2> QUOTE_2
<escaped_string> ::= QUOTE_1 <letter>* QUOTE_1 | QUOTE_2 <letter>* QUOTE_2
```

#### Expressions
```bnf
<primary> ::= "nil" | "true" | "false" | <int> | <number> | <string> | <escaped-string> | <object> | <array> | <cond> | <loop> | <block-expr> | <fun-expr> | <dbg> | <pun> | <identifier> | "(" <expr> ")"
<object> ::= "new" <identifier> "{" ( <tfield> ( "," <tfield> )* )? "}"
<tfield> ::= <identifier> ":" <expr>
<array> ::= "[" ( <expr> ( "," <expr> )* ) "]"
<cond> ::= "cond" "{" ( <case> ( "," <case> )* )? <else-case> "}"
<case> ::= <expr> ":" <expr>
<else-case> ::= "else" ":" <expr>
<loop> ::= "loop" "(" <expr> ";" <expr> ";" <expr> ")" <block>
<block-expr> ::= "{" <statement>* "}"
<dbg> ::= "dbg" "(" <expr> ")"
<fun-expr> ::= "fun" "(" ( <identifier> ( "," <identifier> )* )? ")" "->" <expr>
<pun> ::= "pun" "(" <identifier> "," <expr> ")"
<access> ::= <primary> ( ( "." <identifier> ) | ( "[" <expr> "]" ) )*
<unary> ::= ( "?" | "-" | "!" | "~" ) <access>
<call> ::= <unary> "(" ( <expr> ( "," <expr> )* )? ")"
<prefix> ::= ( "?" | "-" | "!" )? <call>
<coalesce> ::= <prefix> ( "??" <prefix> )*
<factor> ::= <coalesce> ( ( "%" | "*" | "/" ) <coalesce> )*
<term> ::= <factor> ( ( "+" | "-" ) <factor> )*
<bit-and> ::= <term> ( "&" <term> )*
<bit-xor> ::= <bit-and> ( "^" <bit-and> )*
<bit-or> ::= <bit-xor> ( "|" <bit-xor> )*
<bit-shift> ::= <bit-or> ( ( "<<" | ">>" ) <bit-or> )*
<compare> ::= <term> ( ( ">" | ">=" | "<"| "<=" ) <term> )*
<equality> ::= <compare> ( ( "==" | "!=" ) <compare> )*
<and> ::= <equality> ( "&&" <equality> )*
<or> ::= <and> ( "||" <and> )*
<assign> ::= <or> ( ( "=" | "%=" | "*=" | "+=" | "-=" ) <expr> )?
<expr> ::= <assign>
```

#### Statements
```bnf
<def-stmt> ::= "def" <binding> ( "," <binding> )* ";"
<binding> ::= <identifier> "=" <expr>
<abator> ::= <break> | <continue>
<break> ::= "break" <expr> ";"
<continue> ::= "continue" <expr> ";"
<ret> ::= "ret" <expr> ";"
<expr-stmt> ::= <expr> ";"
```

### Expressions

SECTION WIP

#### Debug Unary Expression

The `dbg` expression allows interactive breakpoints to be used in a _Lepton_ program. It must evaluate `<expr>` and then prompt the user for a command until yielding the result of `<expr>`.

The overall evaluation must follow these steps:
 1. Evaluate `<expr>` as value `V`.
 2. Pause with blocking prompt for user input.
 3. If an invalid command is entered, repeat step 2.
 4. If the command is in the list below, invoke it.
 5. Yield `V` upon continuing.

The `dbg` commands must behave as so:
 - `bt`: Prints the backtrace of call frames. The output is implementation defined.
 - `i`: Prints info of the runtime's state. This is implementation defined.
 - `c`: Continues execution until another debug expression's breakpoint is reached.
    - The backtrace should show names of each callee except for top-level code.
 - `q`: Aborts execution of the program.

#### Shape Punning

The "pun" operator creates a new object given an existing "model" object and value `A`. It must follow this algorithm:
 1. Assert that `model` is a metatable and that `A` is a metatable. `A` should be an array.
 2. Assert that `model` has `N` properties and the array has at least `N` properties. `N` is an unsigned quantity up to `UINT16_MAX`.
 3. Let `S` be the shape / layout of the named property set of `model`.
 4. Let `V` be an ordered, flat collection of all values of `A`.
 5. Let `T` be a new metatable object with layout `S` and property values `V`.
    - The indexed storage of `model` _should_ be copied into `T`'s indexed item storage.
 6. Return `T`.

### Statements

#### Variable Definitions

The `def` keyword introduces a list of variable declarations called _bindings_. Each binding consists of an identifier with a mandatory initializer expression. The bindings also evaluate in order from left to right, so upcoming variables can be defined from previous ones.
 - The implementation _may_ give a compile-time error on duplicate variable identifiers in the same line.
 - **NOTE:** In the _Neu_ implementation, once a name is defined, its location is unique and duplicate mentions of the identifier _should_ re-initialize the variable.

#### Expression Statement

Expression statements are isolated expressions in a block expression. Their inner expression is evaluated normally and its result then discarded _unless_ it is the final expression of the block. If so, the expression is considered as the _result_ of the block.

### Standard Library

SECTION INCOMPLETE

#### Process
 - Type `Process`: This is a builtin, sealed object providing static methods to manage processes and access program arguments.
   - `Process.selfArgs()`: Returns a new list of strings for the process arguments.
   - `Process.execv(name, ...args)`: Launches a forked process and awaits its completion. If the process stalls for an implementation defined timeout, an automatic KILL signal should be passed to it. On completion, the process exit code is returned as a valid integer.
   - `Process.kill(pid)`: Sends a KILL signal to a process by ID. A boolean is returned on exit _unless_ the process killed is that of the interpreter, and `true` is returned on successful termination or `false` otherwise.

#### File I/O

##### FIO constants
 - `FIO.OPT_R = int(0b00)`
 - `FIO.OPT_RW = int(0b10)`
 - `FIO.open(path, flags) -> File`

###### File methods: (File may be an array metatable with used slots for props)
 - `File.path() -> string`
 - `File.getFlag(flag_id) -> boolean`
 - `File.write(buf, n) -> number`
 - `File.read(buf, n) -> number`
 - `File.timestamp() -> number`: TBA

##### String Handling
 - `Fmt.len(s)`: This function is meant for querying the length of a primitive string. If the argument `s` is a string type, its internal length is returned as an `int`. Otherwise, `nil` is returned for error handling.
 - `Fmt.getChar(s, pos)`: This function is meant for querying a single character from a primitive string. If the argument `s` is a string type _and_ `pos` is an `int` in bounds of the string (`[0, N)`), the ASCII letter is returned. Otherwise, `nil` is returned for error handling.
 - `Fmt.slice(s, start, length)`: This function is meant for creating a substring of a primitive string. If the argument `s` is a string type _and_ `start` and `length` would be in bounds of the original string (`(start + length) < N` _and_ `start >= 0`), the ASCII letter is returned. Otherwise, `nil` is returned for error handling.
 - `Fmt.format(fmt, ...args)`: This function is meant to superseede the need for clunky string concatentations or complex format string syntax. A format string is passed in first with `?` placeholders. All argument values that correspond to a `?` must be formatted into the string. The new string is returned.
 - `Fmt.trim(s)`: Returns a string without leading and trailing ASCII whitespace. The space removal is in-place. Thus, purely whitespaced strings must yield empty ones.

##### Console / Misc.
 - `printf`: This is a variadic function for printing formatted text. It prints up to 255 arguments after its required format string. The format string uses `?` as the placeholder for every next argument. If there are more arguments after the formatted string than `?`, they are ignored. If there are less arguments after the formatted string, a blank space is printed per placeholder. `nil` is returned.
 - `prompt`: This is a function meant for a synchronous, blocking read of a LF delimited line. It takes one argument: an optional prompt string. If the prompt is `nil`, no prompt is printed. The user input is read as ASCII into a string and returned. `nil` is returned on any error.
   - The implementation _should_ report an error message for convenience.
 - `assert`: This is a function meant for testing assumptions in a user program. It takes two arguments: a value which must be `true` with a manadatory error message. If the value is `true`, execution continues normally, but other values must abort the interpreter with a failed exit status. It returns `nil` on success.

##### Timer

PLANNED
