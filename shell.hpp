// shell.hpp: the Branch Out program, written for you in shell.cpp.
#pragma once

#include <iosfwd>

// Reads commands from in and answers on out until quit or the end of the input. When log is not nullptr,
// it gets a copy of everything, the commands included. words: a tree of words instead of whole numbers.
// echo: show each command after the prompt, for commands read from a file instead of typed.
int run(std::istream& in, std::ostream& out, std::ostream* log, bool words, bool echo);
