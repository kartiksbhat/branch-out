// shell.cpp: Branch Out, the program around the tree, written for you. It reads a command, asks the Tree
// in bst.hpp and prints the answer, and it copies everything into the log when there is one. Read it to
// see how your Tree is used: Shell is a class template too, so the same code runs a tree of whole numbers
// or a tree of words.
#include "shell.hpp"

#include <istream>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

#include "bst.hpp"

namespace {

const char* const kHelp =
    "Commands:\n"
    "  add 50 30 70     add values; a value already in the tree is skipped\n"
    "  find 30          is a value in the tree?\n"
    "  remove 30        take a value out\n"
    "  in, pre, post    the values in-order, pre-order or post-order\n"
    "  show             the tree on its side, larger values on top\n"
    "  stats            how many values and levels, the smallest and the largest\n"
    "  clear            take every value out\n"
    "  help, quit";

// One value from the text of a command: a whole number of at most 9 digits, perhaps with a - in front.
bool read_value(const std::string& text, int& value) {
    std::size_t start = text[0] == '-' ? 1 : 0;
    std::size_t digits = text.size() - start;
    if (digits == 0 || digits > 9 || text.find_first_not_of("0123456789", start) != std::string::npos)
        return false;
    value = std::stoi(text);
    return true;
}

// In a tree of words every word is a value.
bool read_value(const std::string& text, std::string& value) {
    value = text;
    return true;
}

// The words of a line, split at spaces and tabs.
std::vector<std::string> words_of(const std::string& line) {
    std::istringstream in(line);
    std::vector<std::string> words;
    for (std::string word; in >> word;) words.push_back(word);
    return words;
}

template <typename T>
std::string joined(const std::vector<T>& values) {
    if (values.empty()) return "(the tree is empty)";
    std::ostringstream out;
    for (std::size_t i = 0; i < values.size(); ++i) out << (i ? " " : "") << values[i];
    return out.str();
}

std::string count_of(std::size_t n, const std::string& one) {
    return std::to_string(n) + " " + one + (n == 1 ? "" : "s");
}

template <typename T>
class Shell {
public:
    Shell(std::ostream& out, std::ostream* log, bool words)
        : out_(out), log_(log), kind_(words ? "word" : "whole number"),
          examples_(words ? "mango apple pear" : "50 30 70") {}

    // Everything the program says goes to the screen and, when there is one, to the log.
    void say(const std::string& text) {
        out_ << text << '\n';
        if (log_) *log_ << text << '\n';
    }

    // One command, split into words. false when it is time to stop.
    bool handle(const std::vector<std::string>& words) {
        const std::string& command = words[0];
        std::vector<std::string> args(words.begin() + 1, words.end());
        if (command == "quit") return false;
        if (command == "add") {
            add(args);
        } else if (command == "find" || command == "remove") {
            T value{};
            if (!one_value(command, args, value)) return true;
            if (command == "find") {
                say(args[0] + (tree_.contains(value) ? " is in the tree." : " is not in the tree."));
            } else {
                say(tree_.remove(value) ? "Removed " + args[0] + "." : args[0] + " is not in the tree.");
            }
        } else if (command == "in") {
            say("In-order:   " + joined(tree_.in_order()));
        } else if (command == "pre") {
            say("Pre-order:  " + joined(tree_.pre_order()));
        } else if (command == "post") {
            say("Post-order: " + joined(tree_.post_order()));
        } else if (command == "show") {
            std::string drawing = tree_.drawing();
            say(drawing.substr(0, drawing.size() - 1));
        } else if (command == "stats") {
            stats();
        } else if (command == "clear") {
            say("Took out " + count_of(tree_.size(), "value") + ". The tree is empty again.");
            tree_.clear();
        } else if (command == "help") {
            say(kHelp);
        } else {
            say(command + " is not a command. Type help for the commands.");
        }
        return true;
    }

private:
    std::ostream& out_;
    std::ostream* log_;
    std::string kind_;                            // "whole number" or "word"
    std::string examples_;                        // values for the messages that show how to type
    Tree<T> tree_;

    // add: every value must be readable first, so a mistake adds nothing at all.
    void add(const std::vector<std::string>& args) {
        if (args.empty()) {
            say("Type the values after add, such as: add " + examples_);
            return;
        }
        std::vector<T> values(args.size());
        for (std::size_t i = 0; i < args.size(); ++i) {
            if (!read_value(args[i], values[i])) {
                say(args[i] + " is not a " + kind_ + ", so nothing was added.");
                return;
            }
        }
        std::string already;
        std::size_t added = 0;
        for (std::size_t i = 0; i < values.size(); ++i) {
            if (tree_.insert(values[i])) {
                ++added;
            } else {
                already += " " + args[i];
            }
        }
        if (already.empty()) {
            say("Added " + count_of(added, "value") + ".");
        } else if (added == 0) {
            say("Nothing added. Already in the tree:" + already);
        } else {
            say("Added " + std::to_string(added) + " of " + count_of(values.size(), "value") +
                ". Already in the tree:" + already);
        }
    }

    // find and remove take exactly one value.
    bool one_value(const std::string& command, const std::vector<std::string>& args, T& value) {
        std::string first = examples_.substr(0, examples_.find(' '));
        if (args.size() != 1) {
            say("Type one value after " + command + ", such as: " + command + " " + first);
            return false;
        }
        if (!read_value(args[0], value)) {
            say(args[0] + " is not a " + kind_ + ".");
            return false;
        }
        return true;
    }

    void stats() {
        if (tree_.empty()) {
            say("The tree is empty.");
            return;
        }
        std::ostringstream text;
        std::size_t levels = static_cast<std::size_t>(tree_.height());
        text << count_of(tree_.size(), "value") << " in " << count_of(levels, "level") << ", from "
             << tree_.smallest() << " to " << tree_.largest() << ".";
        say(text.str());
    }
};

template <typename T>
int run_with(std::istream& in, std::ostream& out, std::ostream* log, bool words, bool echo) {
    Shell<T> shell(out, log, words);
    shell.say(std::string("Branch Out: a binary search tree of ") + (words ? "words" : "whole numbers") +
              ". Type help for the commands.");
    std::string line;
    for (;;) {
        out << "tree> ";
        if (!std::getline(in, line)) {
            out << '\n';                          // the input ended (Ctrl+Z or Ctrl+D, or the end of a file)
            break;
        }
        if (echo) out << line << '\n';
        if (log) *log << "tree> " << line << '\n';
        std::vector<std::string> words_typed = words_of(line);
        if (!words_typed.empty() && !shell.handle(words_typed)) break;
    }
    shell.say("Goodbye.");
    return 0;
}

}  // namespace

int run(std::istream& in, std::ostream& out, std::ostream* log, bool words, bool echo) {
    if (words) return run_with<std::string>(in, out, log, words, echo);
    return run_with<int>(in, out, log, words, echo);
}
