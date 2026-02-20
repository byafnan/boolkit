#include "boolkit.h"

#include <iostream>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

using namespace boolkit;

static int usage() {
    std::cerr << "usage:\n"
                 "  boolkit table    \"expr\"            truth table\n"
                 "  boolkit equiv    \"expr1\" \"expr2\"   EQUIVALENT or a counterexample\n"
                 "  boolkit sop      \"expr\"            canonical sum of minterms\n"
                 "  boolkit pos      \"expr\"            canonical product of maxterms\n"
                 "  boolkit simplify \"expr\"            minimal sum of products\n";
    return 2;
}

// Spaces up to the error column, but keep tabs so the caret lines up under the input.
static std::string caretPad(const std::string& input, int column) {
    std::string pad;
    for (int i = 0; i < column - 1 && i < static_cast<int>(input.size()); ++i)
        pad += input[i] == '\t' ? '\t' : ' ';
    return pad;
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8); // so the sigma and pi signs show up in cmd/PowerShell
#endif
    if (argc < 3) return usage();
    std::string cmd = argv[1];
    try {
        if (cmd == "equiv" && argc == 4) {
            std::string result = equiv(argv[2], argv[3]);
            std::cout << result << "\n";
            return result == "EQUIVALENT" ? 0 : 1;
        }
        if (argc != 3) return usage();
        if (cmd == "table") std::cout << truthTable(parse(argv[2]));
        else if (cmd == "sop") std::cout << sop(parse(argv[2])) << "\n";
        else if (cmd == "pos") std::cout << pos(parse(argv[2])) << "\n";
        else if (cmd == "simplify") std::cout << simplify(parse(argv[2])) << "\n";
        else return usage();
    } catch (const ParseError& e) {
        std::cerr << "error at column " << e.column << ": " << e.what() << "\n  " << e.input << "\n  "
                  << caretPad(e.input, e.column) << "^\n";
        return 2;
    }
    return 0;
}
