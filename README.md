# Wolf Bytecode Interpreter

## What is it?
This is a bytecode interpreter for my custom language Wolf. It's a statically typed language with syntax inspired by Python.

**This is currently only available as a command line tool. Read below to see how to run it properly**

## Syntax
Variables and functions are declared using the same syntax as C.
Blocks are written like in python except they end with "end", "continue", or "break". "continue" and "break" also move to the next iteration of the current loop or exit out of it respectively.
Most other things use the same syntax as python.
You can read main.wolf for syntax examples.

## Types
char (8 bit int), int (64 bit int), float, bool, and string
Callable{T, T*} is also a type, which holds a pointer to a function
Types followed by curly braces are generics, the types in the curly braces are type parameters.
Callable{T, T*} requires at least one parameter. That parameter is the return type. The following parameters are the argument types of the callable.

## How to run locally
Once you have the program built, you must call it from the command line and pass the program's file location as an argument.
EX: "./wolf.exe "main.wolf"" runs main.wolf on Windows

If you're on Windows, you can try to use the exe in the repo.

If you aren't on Windows or that doesn't work, you can install g++ or another c++ compiler.
If you use gcc, you can use "g++ -I include -c *.cpp -g" from within the project folder. Afterwords, you can use "g++ -o wolf.exe *.o"
On other compilers, you can find equivalent commands to build all c++ files into one executable.

![Example of terminal Output](./screenshots/screenshot.png)

## AI Disclosure
AI was used on this project to assist in debugging memory errors a couple of times during the production of this code. For the most part, I avoided using AI to write the code seen here. However, there were a couple of times where I was debugging the same memory error for a while and couldn't find anything helpful online (the error codes were pretty generic and I didn't yet know what things to be looking for that could have caused it) and I gave up and asked Claude. I didn't let it write any code for me but I did let it explain where the error was located and why it was a problem. This helped me not only fix the error, but also be able to more effectively fix similar errors as I ran into them later.
