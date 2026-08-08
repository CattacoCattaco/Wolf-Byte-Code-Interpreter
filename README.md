## Wolf Bytecode Interpreter

# What is it?
This is a bytecode interpreter for my custom language Wolf. It's a statically typed language with syntax inspired by Python.

# Syntax
Variables and functions are declared using the same syntax as C.
Blocks are written like in python except they end with "end", "continue", or "break". "continue" and "break" also move to the next iteration of the current loop or exit out of it respectively.
Most other things use the same syntax as python.
You can read main.wolf for syntax examples.

# Types
char (8 bit int), int (64 bit int), float, bool, and string
Callable{T, T*} is also a type, which holds a pointer to a function
Types followed by curly braces are generics, the types in the curly braces are type parameters.
Callable{T, T*} requires at least one parameter. That parameter is the return type. The following parameters are the argument types of the callable.

# How to run locally
Once you have the program built, you must call it from the command line and pass the program's file location as an argument.

If you're on Windows, you can try to run the exe in the repo 

If you aren't on Windows or that doesn't work, you can install g++ or another c++ compiler.
If you use gcc, you can use "g++ -c *.cpp -g" from within the project folder. Afterwords, you can use "g++ -o wolf.exe *.o"
On other compilers, you can find equivalent commands to build all c++ files into one executable.










































































Hi
