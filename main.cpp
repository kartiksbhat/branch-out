// main.cpp: starts Branch Out. You do not need to change this file.
//   ./branch-out               a tree of whole numbers; type the commands
//   ./branch-out words         a tree of words
//   ./branch-out demo.txt      the commands in demo.txt, one per line (./branch-out words list.txt works too)
// Everything on the screen is also written to output-log.txt: the output log the task asks for.
#include <exception>
#include <fstream>
#include <iostream>
#include <string>

#include "shell.hpp"

int main(int argc, char* argv[]) {
    bool words = false;
    std::string commands;                         // a file of commands, or "" to read the keyboard
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "words") {
            words = true;
        } else if (commands.empty()) {
            commands = arg;
        } else {
            std::cerr << "Use: ./branch-out, ./branch-out words, or either one with a file of commands\n";
            return 2;
        }
    }
    std::ifstream file;
    if (!commands.empty()) {
        file.open(commands);
        if (!file) {
            std::cerr << "Cannot open " << commands << "\n";
            return 2;
        }
    }
    std::ofstream log("output-log.txt");
    if (!log) std::cerr << "Cannot write output-log.txt, so this run has no log.\n";
    std::istream& in = commands.empty() ? std::cin : static_cast<std::istream&>(file);
    try {
        int code = run(in, std::cout, log ? &log : nullptr, words, !commands.empty());
        if (log) std::cout << "The log is in output-log.txt.\n";
        return code;
    } catch (const std::exception& e) {
        std::cerr << "Branch Out stopped: " << e.what() << '\n';
        return 1;
    }
}
