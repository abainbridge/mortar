## Motivation

1. I want to replace MicroPython as the scripting language in my text editor (Code
Trowel) because it adds hundreds of kbytes (*) to the exe size and programs it
generates run slowly. I also think Python has a crazy type system and other
mis-features that I'd like to fix/avoid.

2. I was reading
http://www.cs.columbia.edu/~sedwards/classes/2018/4115-fall/microc.pdf and
thought I should implement a programming language.

3. I want to learn stuff and be creative.

\* The "hundreds of kbytes" figure includes the portion of the C standard
library that MicroPython depends on that otherwise my Text Editor would not.


## The experiment

I don't understand why most scripting languages compile to bytecode and then
interpret that. This requires the following steps:

1. Design a bytecode.
2. Write a compiler.
3. Write an interpreter.

It seems like it would be simpler to not bother with 1 and 3 and instead use
machine code as the bytecode. A side benefit is that programs will run faster.

I think it is easy to generate machine code for x86_64, ARM64 and risvc64, as
long as you don't mind it being 3x larger and slower than an optimizing
compiler would generate. It ought to be easy because it is possible to only
target the common subset of features these architectures support.


## Other things it should do:

* Be embeddable in another program, in the same way Lua is.
* Be statically typed.
* Have syntax inspired by C, Python and maybe a bit of Zig.
* Be good for text processing.
* Have bounds checked, dynamic arrays built-in.
* Prevent bad programs from crashing the host application or accessing its
  data unless explicitly granted.
* Run 100x faster than Python.
* Be written in C.
* Have no dependencies.
* Be small and simple.


## Reasons I don't just use Lua

It isn't very good at string processing. For example, in Python I can say:

    lines = some_big_string.split("\n")
    for l in lines:
        if l[-1] == 'q':
            print("line ends with q")

In Lua I have to say something like this:

    for l in some_big_string:gmatch("([^\r\n]*)[\r\n]?") do
        if l:sub(-1) == "q" then
            print("line ends with q")
        end
    end

And then there's the fact that Lua syntax is foreign to me. I want normal
syntax, not weird syntax. I'm thinking of arrays starting from 1.

Also, Lua is overkill for my needs. I don't need a garbage collector. In my
text editor, the scripts are started from a user click or keypress and
terminate before control is returned to the editor. ie they run for a very
short time. A simple arena allocator that is freed on return is fine for my
needs.


## Design decisions

* Arrays:

** Declared as <type>[], eg u8[].

** An array owns the storage for its elements. When an array value is assigned
to a variable, appended to another array, or stored in an existing element, the
destination receives an independent copy. Array-valued elements are copied
recursively. A write through an indexed expression, such as lines[i][j] = byte,
modifies the element in place.

** There is no syntax to declare multi-dimensional arrays. ie "u8[][] foo;" is
not allowed. This might change.

* string is a built-in type, based on u8[].


## Compiler passes

1. Parse. Generates AST, but with type info unpopulated.

2. Program checking. Grows and shrinks an array of scope blocks as tree
traversal progresses. Checks that variables are in scope and don't clash with
an existing one. Calculates the types for all identifiers, expression nodes,
function calls etc.

3. Code gen. Creates a struct to record stack frame info for each function.
Determines locations for all variables and temporaries. Frees the stack frame
info after generating the code for a function.
