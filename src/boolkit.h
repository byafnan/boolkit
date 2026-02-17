#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace boolkit {

const int kMaxVars = 6; // 2^6 = 64 rows, so a whole truth table fits in one uint64_t

// Bad input. `column` is 1-based and points into `input`.
struct ParseError : std::runtime_error {
    int column;
    std::string input;
    ParseError(int col, const std::string& in, const std::string& msg)
        : std::runtime_error(msg), column(col), input(in) {}
};

// A Boolean function stored as its truth table: bit r of `table` is the
// output for row r. In row r, variable i has the value of bit (n-1-i) of r,
// so the first variable is the most significant (row 1 of "AB" is A=0 B=1).
struct Func {
    std::string vars; // sorted, e.g. "ABC"
    uint64_t table = 0;
    int n() const { return static_cast<int>(vars.size()); }
    int rows() const { return 1 << vars.size(); }
    bool at(int row) const { return (table >> row) & 1; }
};

// Adds the letters used in `expr` to `vars` and returns them sorted.
std::string collectVars(const std::string& expr, std::string vars = "");
Func parse(const std::string& expr);
Func parse(const std::string& expr, const std::string& vars);

// One product term of a sum of products. Bits use the same order as rows;
// a bit set in `dontCare` means that variable is left out of the term.
struct Implicant {
    int value;
    int dontCare;
};
// Sets *exact to false when the cover search hit its limit (result correct, maybe not minimal).
std::vector<Implicant> minimize(const Func& f, bool* exact = nullptr);
std::string termString(const Implicant& t, const std::string& vars);

// What each command prints.
std::string truthTable(const Func& f);
std::string equiv(const std::string& expr1, const std::string& expr2);
std::string sop(const Func& f);
std::string pos(const Func& f);
std::string simplify(const Func& f);

} // namespace boolkit
