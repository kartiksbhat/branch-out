// check.cpp: checks your code the way a reviewer would.
//
// Build it and run it in this folder (on Windows, type .\check instead of ./check):
//
//     g++ -std=c++17 -Wall -o check check.cpp shell.cpp
//     ./check
//
// Each line says PASS or FAIL, and a FAIL line says what came back instead. Build check again after every
// change: it holds a copy of your code from the moment it was built. The checks type into your functions
// and read what they print, and checks that save files use temporary files, so your own files stay as they
// are. You do not need to change this file.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
#if defined(_WIN32)
#include <io.h>
#include <atomic>
#include <chrono>
#include <thread>
#else
#include <signal.h>
#include <unistd.h>
#endif

#include "bst.hpp"
#include "shell.hpp"

namespace kitcheck {

constexpr int kSeconds = 10;                      // the most time one check may take
constexpr std::size_t kMaxOutput = 200000;        // the most a check lets your code print

// ---------------------------------------------------------------- what a check can report
struct Failed : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct TooMuchOutput : std::runtime_error {
    TooMuchOutput() : std::runtime_error("") {}
};
struct TypingUsedUp : std::runtime_error {
    TypingUsedUp() : std::runtime_error("") {}
};
struct ReadKeyboard : std::runtime_error {
    ReadKeyboard() : std::runtime_error("") {}
};

void expect(bool ok, const std::string& message) {
    if (!ok) throw Failed(message);
}

// ---------------------------------------------------------------- how values look in a FAIL line
std::string show(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else if (c == '"') out += "\\\"";
        else out += c;
    }
    return out + "\"";
}
std::string show(const char* text) { return show(std::string(text)); }
std::string show(char c) { return std::string("'") + c + "'"; }
std::string show(bool b) { return b ? "true" : "false"; }
std::string show(double x) {
    if (std::isnan(x)) return "nan";
    if (std::isinf(x)) return x > 0 ? "inf" : "-inf";
    std::ostringstream s;
    s << std::setprecision(12) << x;
    return s.str();
}
template <class T>
std::enable_if_t<std::is_integral_v<T>, std::string> show(T value) { return std::to_string(value); }
template <class T>
std::string show(const std::optional<T>& value) { return value ? show(*value) : "nothing (std::nullopt)"; }
template <class T>
std::string show(const std::vector<T>& values) {
    std::string out = "{";
    for (std::size_t i = 0; i < values.size(); ++i) out += (i ? ", " : "") + show(values[i]);
    return out + "}";
}

// ---------------------------------------------------------------- text helpers
bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

int count(const std::string& text, const std::string& part) {
    int n = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

// The last few lines of a screen, to show in a FAIL line.
std::string tail(const std::string& screen, std::size_t n = 6) {
    std::vector<std::string> lines = lines_of(screen);
    while (!lines.empty() && lines.back().find_first_not_of(' ') == std::string::npos) lines.pop_back();
    if (lines.empty()) return "\n| (nothing was printed)";
    std::string out;
    for (std::size_t i = lines.size() > n ? lines.size() - n : 0; i < lines.size(); ++i) {
        std::string line = lines[i].size() > 88 ? lines[i].substr(0, 85) + "..." : lines[i];
        out += "\n| " + line;
    }
    return out;
}

bool near(double a, double b, double tolerance = 1e-9) {
    return std::fabs(a - b) <= tolerance * std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
}

// ---------------------------------------------------------------- files
std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw Failed("could not open " + path + ": run check in the starter folder (the one with check.cpp)");
    std::ostringstream text;
    text << file.rdbuf();
    std::string s = text.str();
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

void write_file(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
}

// A file in this folder for one check, deleted when the check ends. .gitignore keeps check-temp-* out of git.
struct TempFile {
    std::string path;
    explicit TempFile(const std::string& name, const std::string& text = "") : path("check-temp-" + name) {
        std::remove(path.c_str());
        if (!text.empty()) write_file(path, text);
    }
    ~TempFile() { std::remove(path.c_str()); }
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
};

// ---------------------------------------------------------------- a pretend keyboard and screen
// Screen collects what your code prints. It stops a check that prints far too much (a loop that never ends).
class Screen : public std::streambuf {
public:
    std::string text;

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) return traits_type::not_eof(ch);
        if (text.size() >= kMaxOutput) throw TooMuchOutput();
        text.push_back(traits_type::to_char_type(ch));
        return ch;
    }
    std::streamsize xsputn(const char* s, std::streamsize n) override {
        if (text.size() + static_cast<std::size_t>(n) > kMaxOutput) throw TooMuchOutput();
        text.append(s, static_cast<std::size_t>(n));
        return n;
    }
};

// Keys hands your code one typed line at a time, like a person pressing Enter, and shows each line on the
// screen when your code reads it. After the last line it says "end of input", the way Ctrl+Z or Ctrl+D does.
class Keys : public std::streambuf {
public:
    Keys(std::vector<std::string> lines, Screen* echo) : lines_(std::move(lines)), echo_(echo) {}

protected:
    int_type underflow() override {
        if (gptr() < egptr()) return traits_type::to_int_type(*gptr());
        if (next_ >= lines_.size()) {
            if (++reads_after_end_ > 200) throw TypingUsedUp();
            return traits_type::eof();
        }
        line_ = lines_[next_++] + "\n";
        if (echo_) echo_->text += line_;
        setg(&line_[0], &line_[0], &line_[0] + line_.size());
        return traits_type::to_int_type(*gptr());
    }

private:
    std::vector<std::string> lines_;
    Screen* echo_;
    std::size_t next_ = 0;
    int reads_after_end_ = 0;
    std::string line_;
};

// A session: in is the keyboard (the lines you give), out is the screen. screen() is everything shown,
// typed lines included, as a terminal would show it.
struct Session {
    Screen shown;
    Keys keys;
    std::istream in;
    std::ostream out;
    explicit Session(std::vector<std::string> typed = {})
        : keys(std::move(typed), &shown), in(&keys), out(&shown) {
        in.exceptions(std::ios::badbit);
        out.exceptions(std::ios::badbit);
    }
    const std::string& screen() const { return shown.text; }
};

// Stands in for std::cin during a check: the checks type through the in stream your functions receive.
class NoKeyboard : public std::streambuf {
protected:
    int_type underflow() override { throw ReadKeyboard(); }
};

// ---------------------------------------------------------------- the list of checks
struct Check {
    std::string name;
    void (*fn)();
};

std::vector<Check>& all_checks() {
    static std::vector<Check> list;
    return list;
}

bool add(const char* name, void (*fn)()) {
    all_checks().push_back({name, fn});
    return true;
}

#define KIT_JOIN2(a, b) a##b
#define KIT_JOIN(a, b) KIT_JOIN2(a, b)
#define CHECK(name)                                                                                    \
    static void KIT_JOIN(kit_check_, __LINE__)();                                                     \
    [[maybe_unused]] static const bool KIT_JOIN(kit_added_, __LINE__) =                               \
        add(name, KIT_JOIN(kit_check_, __LINE__));                                                     \
    static void KIT_JOIN(kit_check_, __LINE__)()

// ---------------------------------------------------------------- the checks for this task
// A value that counts how many of its kind are alive, to see that the tree deletes its nodes. It can be
// compared with < and nothing else, which is all a Tree may ask of its values.
struct Tracked {
    static int alive;
    int number;
    explicit Tracked(int n) : number(n) { ++alive; }
    Tracked(const Tracked& other) : number(other.number) { ++alive; }
    Tracked& operator=(const Tracked& other) {
        number = other.number;
        return *this;
    }
    ~Tracked() { --alive; }
};
int Tracked::alive = 0;
bool operator<(const Tracked& x, const Tracked& y) { return x.number < y.number; }
std::ostream& operator<<(std::ostream& out, const Tracked& t) { return out << t.number; }

const std::vector<int> kValues = {50, 30, 70, 20, 40, 60, 80, 65};
const std::vector<int> kPreOrder = {50, 30, 20, 40, 70, 60, 65, 80};

// Inserts the values into tree in this order: 50 30 70 20 40 60 80 65 unless told otherwise.
void fill(Tree<int>& tree, const std::vector<int>& values = kValues) {
    for (int v : values) tree.insert(v);
}

// Text line by line, each line after "| ", for a FAIL message.
std::string as_shown(const std::string& text) {
    std::string shown;
    for (const std::string& line : lines_of(text)) shown += "\n| " + line;
    return shown;
}

CHECK("a new Tree is empty, and its drawing says so") {
    Tree<int> tree;
    expect(tree.size() == 0 && tree.empty(), "a new Tree should have size() 0, but it has " + show(tree.size()));
    expect(tree.drawing() == "(empty)\n", "drawing() of a new Tree gave " + show(tree.drawing()));
}

CHECK("a Tree cannot be copied, because it owns its nodes") {
    expect(!std::is_copy_constructible_v<Tree<int>> && !std::is_copy_assignable_v<Tree<int>>,
           "Tree(const Tree&) and operator= should stay = delete: two trees would share the same nodes "
           "and delete them twice");
}

CHECK("insert adds a value once, and refuses a value already in the tree") {
    Tree<int> tree;
    expect(tree.insert(50), "insert(50) into an empty tree should return true");
    expect(tree.size() == 1, "after insert(50), size() is " + show(tree.size()) + ", expected 1");
    expect(!tree.insert(50), "insert(50) a second time should return false: 50 is already there");
    expect(tree.size() == 1, "a refused insert changed size() to " + show(tree.size()));
    expect(tree.insert(30) && tree.insert(70) && tree.size() == 3,
           "after inserting 30 and 70 too, size() is " + show(tree.size()) + ", expected 3");
}

CHECK("insert puts smaller values on the left and larger values on the right") {
    Tree<int> tree;
    fill(tree);
    std::string want = "        80\n    70\n            65\n        60\n50\n        40\n    30\n        20\n";
    expect(tree.drawing() == want, "after inserting 50 30 70 20 40 60 80 65, drawing() should be:" +
                                       as_shown(want) + "\nbut it is:" + as_shown(tree.drawing()));
}

CHECK("contains finds every value that was inserted, and nothing else") {
    Tree<int> tree;
    expect(!tree.contains(50), "an empty tree contains nothing, but contains(50) is true");
    fill(tree);
    for (int v : kValues) expect(tree.contains(v), "contains(" + show(v) + ") is false after inserting it");
    for (int v : {10, 35, 55, 66, 90})
        expect(!tree.contains(v), "contains(" + show(v) + ") is true, but " + show(v) + " was never inserted");
}

CHECK("a long branch: 1000 values inserted in sorted order") {
    Tree<int> tree;
    for (int v = 1; v <= 1000; ++v) tree.insert(v);
    expect(tree.size() == 1000, "1000 values were inserted, but size() is " + show(tree.size()));
    expect(tree.contains(1) && tree.contains(500) && tree.contains(1000),
           "contains() should find 1, 500 and 1000 among the values 1 to 1000");
    expect(!tree.contains(0) && !tree.contains(1001), "contains() found 0 or 1001, which were never inserted");
}

CHECK("in_order gives the values smallest first") {
    Tree<int> tree;
    expect(tree.in_order().empty(), "in_order() of an empty tree gave " + show(tree.in_order()));
    fill(tree);
    std::vector<int> want = {20, 30, 40, 50, 60, 65, 70, 80};
    expect(tree.in_order() == want, "in_order() gave " + show(tree.in_order()) + ", expected " + show(want));
}

CHECK("pre_order visits a node before its branches, post_order after them") {
    Tree<int> tree;
    fill(tree);
    std::vector<int> post = {20, 40, 30, 65, 60, 80, 70, 50};
    expect(tree.pre_order() == kPreOrder,
           "pre_order() gave " + show(tree.pre_order()) + ", expected " + show(kPreOrder));
    expect(tree.post_order() == post, "post_order() gave " + show(tree.post_order()) + ", expected " + show(post));
    Tree<int> none;
    expect(none.pre_order().empty() && none.post_order().empty(), "an empty tree should give two empty lists");
}

CHECK("height counts the levels: 0 for an empty tree, 1 for a root alone") {
    Tree<int> tree;
    expect(tree.height() == 0, "height() of an empty tree is " + show(tree.height()) + ", expected 0");
    tree.insert(50);
    expect(tree.height() == 1, "height() of a tree with only 50 is " + show(tree.height()) + ", expected 1");
    fill(tree);
    expect(tree.height() == 4, "50 30 70 20 40 60 80 65 make 4 levels (50, 70, 60 and 65), but height() is " +
                                   show(tree.height()));
    Tree<int> chain;
    fill(chain, {1, 2, 3, 4, 5});
    expect(chain.height() == 5, "1 2 3 4 5 in that order make one branch of 5 levels, but height() is " +
                                    show(chain.height()));
}

CHECK("smallest and largest, and std::out_of_range when the tree is empty") {
    Tree<int> tree;
    fill(tree);
    expect(tree.smallest() == 20, "smallest() gave " + show(tree.smallest()) + ", expected 20");
    expect(tree.largest() == 80, "largest() gave " + show(tree.largest()) + ", expected 80");
    Tree<int> none;
    for (const char* name : {"smallest", "largest"}) {
        std::string what = "nothing";
        try {
            if (std::string(name) == "smallest") {
                none.smallest();
            } else {
                none.largest();
            }
        } catch (const std::out_of_range& e) {
            what = e.what();
        }
        expect(what == "the tree is empty", std::string(name) + "() on an empty tree should throw "
                                            "std::out_of_range(\"the tree is empty\"), but it threw " + what);
    }
}

CHECK("remove takes out a leaf") {
    Tree<int> tree;
    fill(tree);
    expect(tree.remove(20), "remove(20) should return true: 20 is in the tree");
    expect(tree.size() == 7 && !tree.contains(20),
           "after remove(20), size() should be 7 and contains(20) false; size() is " + show(tree.size()));
    std::vector<int> want = {50, 30, 40, 70, 60, 65, 80};
    expect(tree.pre_order() == want, "after remove(20), pre_order() gave " + show(tree.pre_order()) +
                                         ", expected " + show(want));
}

CHECK("remove of a value with one branch: the branch moves up into its place") {
    Tree<int> tree;
    fill(tree);
    expect(tree.remove(60), "remove(60) should return true: 60 is in the tree");
    std::vector<int> want = {50, 30, 20, 40, 70, 65, 80};
    expect(tree.pre_order() == want, "60 has only a right branch (65), so 65 should take its place. After "
                                     "remove(60), pre_order() gave " + show(tree.pre_order()) + ", expected " +
                                         show(want));
    tree.remove(20);
    expect(tree.remove(30), "remove(30) should return true: 30 is in the tree");
    want = {50, 40, 70, 65, 80};
    expect(tree.pre_order() == want, "after remove(20) and remove(30), pre_order() gave " +
                                         show(tree.pre_order()) + ", expected " + show(want));
}

CHECK("remove of a value with two branches: the next larger value takes its place") {
    Tree<int> tree;
    fill(tree);
    expect(tree.remove(50), "remove(50) should return true: 50 is in the tree");
    std::vector<int> want = {60, 30, 20, 40, 70, 65, 80};
    expect(tree.pre_order() == want, "60, the smallest value on the right of 50, should take its place. "
                                     "After remove(50), pre_order() gave " + show(tree.pre_order()) +
                                         ", expected " + show(want));
    expect(tree.remove(70), "remove(70) should return true: 70 is in the tree");
    want = {60, 30, 20, 40, 80, 65};
    expect(tree.pre_order() == want, "then remove(70): pre_order() gave " + show(tree.pre_order()) +
                                         ", expected " + show(want));
    std::vector<int> sorted = {20, 30, 40, 60, 65, 80};
    expect(tree.size() == 6 && tree.in_order() == sorted,
           "after the two removes, in_order() gave " + show(tree.in_order()) + " and size() " + show(tree.size()));
}

CHECK("remove of a value that is not there returns false and changes nothing") {
    Tree<int> tree;
    expect(!tree.remove(50), "remove(50) on an empty tree should return false");
    fill(tree);
    expect(!tree.remove(55), "remove(55) should return false: 55 is not in the tree");
    expect(tree.size() == 8 && tree.pre_order() == kPreOrder,
           "remove(55) changed the tree: pre_order() is now " + show(tree.pre_order()));
}

CHECK("remove every value, the root each time, until the tree is empty") {
    Tree<int> tree;
    fill(tree);
    std::vector<int> left = {20, 30, 40, 50, 60, 65, 70, 80};
    while (!left.empty()) {
        std::vector<int> pre = tree.pre_order();
        expect(!pre.empty(), "pre_order() is empty, but " + show(left) + " should still be in the tree");
        int root = pre.front();
        expect(tree.remove(root), "remove(" + show(root) + ") of the root returned false");
        left.erase(std::find(left.begin(), left.end(), root));
        expect(tree.in_order() == left && tree.size() == left.size(),
               "after removing the root " + show(root) + ", in_order() gave " + show(tree.in_order()) +
                   ", expected " + show(left));
    }
    expect(tree.empty() && tree.height() == 0 && tree.drawing() == "(empty)\n",
           "after removing every value, the tree should be empty with height() 0");
}

CHECK("a Tree deletes every node when it ends: no leaks") {
    Tracked::alive = 0;
    {
        Tree<Tracked> tree;
        for (int v : kValues) tree.insert(Tracked(v));
        expect(Tracked::alive == 8,
               "8 values were inserted, so 8 should live in the nodes, but " + show(Tracked::alive) + " do");
    }
    expect(Tracked::alive == 0, show(Tracked::alive) + " of the 8 values are still alive after their Tree "
                                                       "ended: destroy() should delete every node");
}

CHECK("remove and clear delete the nodes they take out, and the tree still works") {
    Tracked::alive = 0;
    Tree<Tracked> tree;
    for (int v : kValues) tree.insert(Tracked(v));
    tree.remove(Tracked(50));
    tree.remove(Tracked(20));
    expect(Tracked::alive == 6, "after 8 inserts and 2 removes, 6 values should be alive, but " +
                                    show(Tracked::alive) + " are: remove_from() should delete the node it "
                                                           "takes out");
    tree.clear();
    expect(Tracked::alive == 0 && tree.empty(),
           "clear() should delete every node, but " + show(Tracked::alive) + " values are still alive");
    expect(tree.insert(Tracked(7)) && tree.size() == 1 && tree.contains(Tracked(7)),
           "after clear(), the tree should work again: insert and find 7");
}

CHECK("the same Tree works for words: Tree<std::string>") {
    Tree<std::string> tree;
    for (const char* word : {"mango", "apple", "pear", "banana", "Zebra", "cherry", "apple"}) tree.insert(word);
    std::vector<std::string> want = {"Zebra", "apple", "banana", "cherry", "mango", "pear"};
    expect(tree.size() == 6, "6 different words were inserted, but size() is " + show(tree.size()));
    expect(tree.in_order() == want, "in_order() gave " + show(tree.in_order()) + ", expected " + show(want) +
                                        " (capitals come before small letters)");
    expect(tree.remove("mango") && tree.pre_order().front() == "pear",
           "after remove(\"mango\"), the root should be \"pear\", the smallest word on its right");
}

CHECK("the program: add, find, remove and the three orders, with every command in the log") {
    Session s({"add 50 30 70 20 40 60 80 65", "find 65", "find 55", "remove 50", "in", "pre", "post", "quit"});
    std::ostringstream log;
    int code = run(s.in, s.out, &log, false, false);
    for (const char* text : {"Added 8 values.", "65 is in the tree.", "55 is not in the tree.", "Removed 50.",
                             "In-order:   20 30 40 60 65 70 80", "Pre-order:  60 30 20 40 70 65 80",
                             "Post-order: 20 40 30 65 80 70 60", "Goodbye."})
        expect(contains(s.screen(), text), "the screen should show " + show(text) + " It shows:" +
                                               tail(s.screen(), 10));
    expect(contains(log.str(), "tree> remove 50\nRemoved 50.\n"),
           "the log should hold each command and its answer. It holds:" + as_shown(log.str()));
    expect(code == 0, "run() returned " + show(code) + "; expected 0");
}

CHECK("the program: words, stats, and clear messages for mistakes") {
    Session s({"add mango apple pear", "add apple kiwi", "stats", "in", "quit"});
    run(s.in, s.out, nullptr, true, false);
    for (const char* text : {"Added 3 values.", "Added 1 of 2 values. Already in the tree: apple",
                             "4 values in 3 levels, from apple to pear.", "In-order:   apple kiwi mango pear"})
        expect(contains(s.screen(), text), "with words, the screen should show " + show(text) + " It shows:" +
                                               tail(s.screen(), 8));
    Session n({"add 5 x7 9", "find", "fly", "stats", "quit"});
    run(n.in, n.out, nullptr, false, false);
    for (const char* text : {"x7 is not a whole number, so nothing was added.",
                             "Type one value after find, such as: find 50",
                             "fly is not a command. Type help for the commands.", "The tree is empty."})
        expect(contains(n.screen(), text), "the screen should show " + show(text) + " It shows:" +
                                               tail(n.screen(), 8));
}

// ---------------------------------------------------------------- running them
const char* running = nullptr;        // the check that is running now
std::size_t running_no = 0;
bool on_terminal = false;

const char* const kCrashMemory =
    "your code crashed the program: it used memory it does not own. Usual causes: an index past\n"
    "        the end of an array or vector, a pointer to nothing (nullptr), an object already deleted,\n"
    "        or a function that keeps calling itself.";
const char* const kCrashDivide =
    "your code crashed the program: a whole number was divided by zero. Check the number before\n"
    "        you divide with / or %.";
const char* const kCrashStack =
    "your code crashed the program: the stack ran out, which usually means a function keeps calling\n"
    "        itself and never reaches the case that stops it.";
const char* const kCrashAbort =
    "your code stopped the program (abort). Read any message printed just above. Usual causes: * or\n"
    "        .value() on an empty std::optional, an index past the end of a vector, an exception thrown\n"
    "        out of a destructor, or memory deleted twice.";
const char* const kCrashOther = "your code crashed the program.";
const char* const kTooSlow =
    "still running after 10 seconds: look for a loop that never ends. A stream that failed (for\n"
    "        example after letters where a number was expected) and was never cleared is the usual cause.";

void raw_write(const char* text) {    // safe to use while the program is crashing
#if defined(_WIN32)
    int ignored = _write(1, text, static_cast<unsigned>(std::strlen(text)));
#else
    ssize_t ignored = ::write(1, text, std::strlen(text));
#endif
    (void)ignored;
}

[[noreturn]] void stop(const char* why) {
    raw_write(on_terminal ? "\r  FAIL  " : "  FAIL  ");
    raw_write(running ? running : "(between two checks)");
    raw_write("\n        ");
    raw_write(why);
    char line[160];
    std::snprintf(line, sizeof line, "\n\nThe checks stopped at check %u of %u. Fix this one, then build check "
                  "and run it again.\n", static_cast<unsigned>(running_no),
                  static_cast<unsigned>(all_checks().size()));
    raw_write(line);
    std::_Exit(1);
}

extern "C" void kit_on_signal(int sig) {
    if (sig == SIGABRT) stop(kCrashAbort);
    if (sig == SIGFPE) stop(kCrashDivide);
    if (sig == SIGSEGV) stop(kCrashMemory);
#if !defined(_WIN32)
    if (sig == SIGBUS) stop(kCrashMemory);
    if (sig == SIGALRM) stop(kTooSlow);
#endif
    stop(kCrashOther);
}

#if defined(_WIN32)
// Windows reports a crash as an exception code, not a signal. The first field of EXCEPTION_POINTERS
// points to an EXCEPTION_RECORD, whose first field is that code.
}  // namespace kitcheck
struct _EXCEPTION_POINTERS;
typedef long(__stdcall* KitCrashFilter)(struct _EXCEPTION_POINTERS*);
extern "C" __declspec(dllimport) KitCrashFilter __stdcall SetUnhandledExceptionFilter(KitCrashFilter);
namespace kitcheck {

long __stdcall on_crash(struct _EXCEPTION_POINTERS* info) {
    unsigned long code = **reinterpret_cast<unsigned long**>(info);
    if (code == 0xC0000005UL) stop(kCrashMemory);   // access violation
    if (code == 0xC0000094UL) stop(kCrashDivide);   // integer divide by zero
    if (code == 0xC00000FDUL) stop(kCrashStack);    // stack overflow
    stop(kCrashOther);
}

std::atomic<long long> deadline{0};   // milliseconds on the steady clock; 0 while no check runs

long long now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
void watch_for_crashes() {
    SetUnhandledExceptionFilter(on_crash);
    std::signal(SIGABRT, kit_on_signal);
    std::thread([] {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            long long at = deadline.load();
            if (at && now_ms() > at) stop(kTooSlow);
        }
    }).detach();
}
void arm() { deadline = now_ms() + kSeconds * 1000LL; }
void disarm() { deadline = 0; }
#else
void watch_for_crashes() {
    static char spare_stack[1 << 16];     // the crash report needs a stack even when the stack ran out
    stack_t spare;
    std::memset(&spare, 0, sizeof spare);
    spare.ss_sp = spare_stack;
    spare.ss_size = sizeof spare_stack;
    sigaltstack(&spare, nullptr);
    struct sigaction action;
    std::memset(&action, 0, sizeof action);
    action.sa_handler = kit_on_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_ONSTACK;
    for (int sig : {SIGSEGV, SIGBUS, SIGFPE, SIGABRT, SIGALRM}) sigaction(sig, &action, nullptr);
}
void arm() { alarm(kSeconds); }
void disarm() { alarm(0); }
#endif

std::string kind_of(const std::exception& e) {
    if (dynamic_cast<const std::invalid_argument*>(&e)) return "std::invalid_argument";
    if (dynamic_cast<const std::out_of_range*>(&e)) return "std::out_of_range";
    if (dynamic_cast<const std::length_error*>(&e)) return "std::length_error";
    if (dynamic_cast<const std::domain_error*>(&e)) return "std::domain_error";
    if (dynamic_cast<const std::logic_error*>(&e)) return "std::logic_error";
    if (dynamic_cast<const std::overflow_error*>(&e)) return "std::overflow_error";
    if (dynamic_cast<const std::range_error*>(&e)) return "std::range_error";
    if (dynamic_cast<const std::ios_base::failure*>(&e)) return "std::ios_base::failure";
    if (dynamic_cast<const std::runtime_error*>(&e)) return "std::runtime_error";
    if (dynamic_cast<const std::bad_alloc*>(&e)) return "std::bad_alloc";
    if (dynamic_cast<const std::bad_cast*>(&e)) return "std::bad_cast";
    return "an exception";
}

std::string explain_current() {
    try {
        throw;
    } catch (const Failed& e) {
        return e.what();
    } catch (const TooMuchOutput&) {
        return "your code printed more than 200,000 characters, so a loop probably never ends. A stream that "
               "failed (for example after letters where a number was expected) and was never cleared is the "
               "usual cause.";
    } catch (const TypingUsedUp&) {
        return "your code kept reading after the typing ran out. When reading fails at the end of input, leave "
               "the loop.";
    } catch (const ReadKeyboard&) {
        return "your code read from std::cin. Read from the in stream your function receives, so the checks "
               "(and anything else) can type into it.";
    } catch (const std::logic_error& e) {
        std::string what = e.what();
        if (what.rfind("TODO ", 0) == 0) return "not written yet: " + what;
        return "your code threw " + kind_of(e) + ": " + what;
    } catch (const std::bad_optional_access&) {
        return "your code threw std::bad_optional_access: it used .value() on an empty std::optional.";
    } catch (const std::exception& e) {
        return "your code threw " + kind_of(e) + ": " + e.what();
    } catch (...) {
        return "your code threw something that is not a std::exception.";
    }
}

// Lines of at most 92 characters, so the report fits a terminal 100 characters wide. Lines that start
// with "| " show your program's screen and stay as they are.
std::string wrap(const std::string& text, std::size_t width = 92) {
    std::string out;
    for (const std::string& line : lines_of(text)) {
        if (!out.empty()) out += "\n";
        if (line.rfind("| ", 0) == 0 || line.size() <= width) {
            out += line;
            continue;
        }
        std::string rest = line;
        while (rest.size() > width) {
            std::size_t cut = rest.rfind(' ', width);
            if (cut == std::string::npos || cut == 0) cut = width;
            out += rest.substr(0, cut) + "\n";
            rest = rest.substr(rest[cut] == ' ' ? cut + 1 : cut);
        }
        out += rest;
    }
    return out;
}

void say(const std::string& text) {
    std::fputs(text.c_str(), stdout);
    std::fflush(stdout);
}

int run_all() {
#if defined(_WIN32)
    on_terminal = _isatty(_fileno(stdout)) != 0;
#else
    on_terminal = isatty(fileno(stdout)) != 0;
#endif
    watch_for_crashes();
    std::streambuf* real_cout = std::cout.rdbuf();
    std::streambuf* real_cerr = std::cerr.rdbuf();
    std::streambuf* real_clog = std::clog.rdbuf();
    std::streambuf* real_cin = std::cin.rdbuf();

    say("Checking your code\n\n");
    std::size_t passed = 0;
    for (const Check& c : all_checks()) {
        running = c.name.c_str();
        ++running_no;
        if (on_terminal) say("  ....  " + c.name);
        Screen stray;
        NoKeyboard no_keys;
        std::cout.rdbuf(&stray);
        std::cerr.rdbuf(&stray);
        std::clog.rdbuf(&stray);
        std::cin.rdbuf(&no_keys);
        std::cin.exceptions(std::ios::badbit);
        std::string problem;
        arm();
        try {
            c.fn();
        } catch (...) {
            problem = explain_current();
            if (problem.empty()) problem = "failed";
        }
        disarm();
        std::cout.rdbuf(real_cout);
        std::cerr.rdbuf(real_cerr);
        std::clog.rdbuf(real_clog);
        std::cin.rdbuf(real_cin);
        std::cin.exceptions(std::ios::goodbit);
        std::cin.clear();
        if (!problem.empty() && !stray.text.empty() && problem.rfind("not written yet", 0) != 0)
            problem += "\n(Your code also printed to std::cout. Print to the out stream your function receives.)";
        std::string line = (on_terminal ? "\r" : "") + std::string(problem.empty() ? "  PASS  " : "  FAIL  ") + c.name;
        if (!problem.empty()) {
            for (const std::string& part : lines_of(wrap(problem))) line += "\n        " + part;
        } else {
            ++passed;
        }
        say(line + "\n");
    }
    running = nullptr;
    say("\n" + std::to_string(passed) + " of " + std::to_string(all_checks().size()) + " checks passed.\n");
    if (passed == all_checks().size())
        say("Your code does everything the checker tests. Now work through the test plan in the guide.\n");
    std::fflush(nullptr);
    std::_Exit(passed == all_checks().size() ? 0 : 1);
}

}  // namespace kitcheck

int main() { return kitcheck::run_all(); }
