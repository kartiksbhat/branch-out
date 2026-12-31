# Branch Out

A binary search tree for the command line, in C++: one class template for whole numbers or words, with insert, search, delete, three traversals, a drawing of the tree and no memory leaks.

**Built for:** Workora C++ Programming, Task 7 (Binary Search Tree)

![The program running in a terminal](screenshot.png)

## What it does

- One Tree class template: the same code holds whole numbers or words
- Adds, finds and removes values, with smaller values on the left and larger on the right
- Removes a value in all three cases: no branch, one branch or two
- Lists the values in-order, pre-order and post-order, and draws the tree on its side
- Counts the levels, and finds the smallest and the largest value
- Deletes every node it made, which the check program counts, and writes an output log

## Build and run it

You need a C++17 compiler: g++ 9 or newer, clang 10 or newer, or Visual Studio 2019 or newer.

1. Build it: `g++ -std=c++17 -Wall -o branch-out main.cpp shell.cpp`
2. Run it: `./branch-out` and type commands such as `add 50 30 70`, `show` and `in`; `help` lists them all. `./branch-out words` makes a tree of words.
3. Make the output log: `./branch-out demo.txt` runs the commands in demo.txt and writes everything to output-log.txt.

## How I checked it

- `g++ -std=c++17 -Wall -o check check.cpp shell.cpp`, then `./check`, runs the checks that came with the task.
- All 20 of 20 automated checks pass, including the memory-leak checks (`screenshot-checks.png`).
- Generated `output-log.txt` using `./branch-out demo.txt` and tested adding, searching, removing (0, 1, and 2 branches), all three traversals, `stats`, and `show` (`screenshot.png`).

![Automated checker passing 20 of 20 checks](screenshot-checks.png)

## What this project taught me

Writing `Tree<T>` as a class template in `bst.hpp` showed how one implementation can handle both numbers and strings using only the `<` operator. Implementing recursive `insert_into`, `remove_from` (especially replacing a two-branch node with the smallest value in its right subtree), and post-order `destroy` gave me hands-on practice with pointer references and avoiding memory leaks.