// Plain test runner: every CHECK counts, failures are printed, exit code is
// the number of failures (0 means all passed).
#include "boolkit.h"

#include <iostream>
#include <string>

using namespace boolkit;

static int checks = 0, failures = 0;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        ++checks;                                                                    \
        if (!(cond)) {                                                               \
            ++failures;                                                              \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #cond "\n"; \
        }                                                                            \
    } while (0)

#define CHECK_EQ(actual, expected)                                                         \
    do {                                                                                   \
        ++checks;                                                                          \
        auto a_ = (actual);                                                                \
        auto e_ = (expected);                                                              \
        if (!(a_ == e_)) {                                                                 \
            ++failures;                                                                    \
            std::cerr << __FILE__ << ":" << __LINE__ << ": " #actual "\n  expected: " << e_ \
                      << "\n  actual:   " << a_ << "\n";                                   \
        }                                                                                  \
    } while (0)

static bool same(const std::string& a, const std::string& b) { return equiv(a, b) == "EQUIVALENT"; }

// Column of the parse error, or -1 if it parsed.
static int errorColumn(const std::string& expr) {
    try {
        parse(expr);
    } catch (const ParseError& e) {
        return e.column;
    }
    return -1;
}

static size_t termCount(const std::string& expr) { return minimize(parse(expr)).size(); }

static void parserPrecedence() {
    CHECK(same("A+BC", "A+(B*C)"));
    CHECK(!same("A+BC", "(A+B)C"));
    CHECK(same("A^BC", "A^(BC)"));    // AND before XOR
    CHECK(same("A+B^C", "A+(B^C)"));  // XOR before OR
    CHECK(!same("A+B^C", "(A+B)^C"));
    CHECK(same("AB'", "A(B')"));      // postfix NOT binds to one letter
    CHECK(!same("AB'", "(AB)'"));
    CHECK(same("!AB", "(!A)B"));
    CHECK(same("~(A+B)", "(A+B)'"));
    CHECK(same("A''", "A"));
    CHECK(same("!A'", "A"));
}

static void juxtaposition() {
    CHECK(same("ABC", "A*B*C"));
    CHECK(same("A B", "A.B"));
    CHECK(same("A&B", "A*B"));
    CHECK(same("A|B", "A+B"));
    CHECK(same("A(B+C)", "A*(B+C)"));
    CHECK(same("(A+B)(A+C)", "A+BC"));
    CHECK(same("A1", "A"));
    CHECK(same("A0", "0"));
}

static void errorColumns() {
    CHECK_EQ(errorColumn("A+"), 3);       // ends after an operator
    CHECK_EQ(errorColumn("A+*B"), 3);
    CHECK_EQ(errorColumn("(A+B"), 1);     // points at the unclosed '('
    CHECK_EQ(errorColumn("(A+B]"), 5);
    CHECK_EQ(errorColumn("A)B"), 2);
    CHECK_EQ(errorColumn("a+b"), 1);      // lowercase
    CHECK_EQ(errorColumn("A + 2"), 5);
    CHECK_EQ(errorColumn(""), 1);
    CHECK_EQ(errorColumn("A^^B"), 3);
    CHECK_EQ(errorColumn("ABCDEFG"), 7);  // 7th variable
    CHECK_EQ(errorColumn("ABCDEF"), -1);  // 6 is fine
}

static void truthTables() {
    // Hand-checked: rows 00,01,10,11 map to bits 0..3 of the table.
    CHECK_EQ(parse("AB").table, 0x8u);    // only row 11
    CHECK_EQ(parse("A+B").table, 0xEu);   // rows 01,10,11
    CHECK_EQ(parse("A^B").table, 0x6u);   // rows 01,10
    CHECK_EQ(parse("A'").table, 0x1u);    // only row 0
    CHECK_EQ(parse("1").table, 0x1u);
    CHECK_EQ(parse("0").table, 0x0u);
    CHECK_EQ(truthTable(parse("A^B")),
             std::string("A B | F\n"
                         "----+--\n"
                         "0 0 | 0\n"
                         "0 1 | 1\n"
                         "1 0 | 1\n"
                         "1 1 | 0\n"));
    // Six variables use all 64 bits: ABCDEF is only the last row.
    CHECK_EQ(parse("ABCDEF").table, 0x8000000000000000ULL);
}

static void identities() {
    // De Morgan
    CHECK(same("(AB)'", "A'+B'"));
    CHECK(same("(A+B)'", "A'B'"));
    CHECK(same("(A+B+C)'", "A'B'C'"));
    CHECK(same("(ABC)'", "A'+B'+C'"));
    // Absorption
    CHECK(same("A+AB", "A"));
    CHECK(same("A(A+B)", "A"));
    CHECK(same("A+A'B", "A+B"));
    // Consensus
    CHECK(same("AB+A'C+BC", "AB+A'C"));
    CHECK(same("(A+B)(A'+C)(B+C)", "(A+B)(A'+C)"));
    // XOR as sum of products
    CHECK(same("A^B", "A'B+AB'"));
    // A failing comparison names the first row that differs (A=1 B=1).
    CHECK_EQ(equiv("A+B", "A^B"),
             std::string("NOT EQUIVALENT\ncounterexample: A=1 B=1 -> first = 1, second = 0"));
    // Variables only on one side still count.
    CHECK(same("A", "A+BB'"));
}

static void canonicalForms() {
    // Hand-checked: A'B + AB' is 1 on rows 01 and 10, 0 on rows 00 and 11.
    CHECK_EQ(sop(parse("A'B + AB'")), std::string("F(A,B) = \xCE\xA3m(1,2)\nF = A'B + AB'"));
    CHECK_EQ(pos(parse("A'B + AB'")), std::string("F(A,B) = \xCE\xA0M(0,3)\nF = (A+B)(A'+B')"));
    CHECK_EQ(sop(parse("A+BC")), std::string("F(A,B,C) = \xCE\xA3m(3,4,5,6,7)\nF = A'BC + AB'C' + AB'C + ABC' + ABC"));
    CHECK_EQ(pos(parse("A+BC")), std::string("F(A,B,C) = \xCE\xA0M(0,1,2)\nF = (A+B+C)(A+B+C')(A+B'+C)"));
    CHECK_EQ(sop(parse("AA'")), std::string("F(A) = \xCE\xA3m()\nF = 0"));
    CHECK_EQ(pos(parse("A+A'")), std::string("F(A) = \xCE\xA0M()\nF = 1"));
}

static void simplification() {
    struct Case {
        const char* expr;
        const char* expected;
        size_t terms;
    };
    const Case cases[] = {
        // The four terms with A=1 cover every B,C: just A.
        {"AB'C + ABC + AB'C' + ABC'", "F = A", 1},
        // (A+B)(A+B') = A, then A + A'C = A + C.
        {"(A+B)(A+B') + A'C", "F = A + C", 2},
        // Rows 1,2,3,5,6,7: zero only when B=C=0.
        {"B(A+C) + B'C + A'BC'", "F = B + C", 2},
        // C is 0 in every term.
        {"A'B'C' + A'BC' + AB'C' + ABC'", "F = C'", 1},
        // BC is the consensus term and A'B'C sits inside A'C.
        {"AB + A'C + BC + A'B'C", "F = A'C + AB", 2},
        // Four corners of the 4-variable map.
        {"A'B'C'D' + A'B'CD' + AB'C'D' + AB'CD'", "F = B'D'", 1},
        // XOR cannot be reduced.
        {"A^B^C", "F = A'B'C + A'BC' + AB'C' + ABC", 4},
        {"A + A'", "F = 1", 1},
        {"AA'", "F = 0", 0},
    };
    for (const Case& c : cases) {
        Func f = parse(c.expr);
        std::string result = simplify(f);
        CHECK_EQ(result, std::string(c.expected));
        CHECK_EQ(termCount(c.expr), c.terms);
        CHECK(same(c.expr, result.substr(4)));  // drop "F = "
    }
    // Cyclic cover: minterms 0,1,2,5,6,7 have no essential primes; the best is 3 terms.
    CHECK_EQ(termCount("A'B'C' + A'B'C + A'BC' + AB'C + ABC' + ABC"), 3u);
}

// Every minimized result must equal the original function. Uses a fixed
// pseudo-random sequence so a failure is repeatable.
static void randomSixVariableFunctions() {
    uint64_t seed = 12345;
    for (int k = 0; k < 200; ++k) {
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        Func f;
        f.vars = "ABCDEF";
        f.table = seed;
        uint64_t rebuilt = 0;
        for (const Implicant& t : minimize(f))
            for (int r = 0; r < 64; ++r)
                if ((r & ~t.dontCare) == t.value) rebuilt |= 1ULL << r;
        CHECK_EQ(rebuilt, f.table);
    }
}

// "Exactly 2 or 3 of A..F are 1": 60 primes, each covering 2 of 35 minterms. The exact
// search would run for hours, so it must stop at the limit and still return a correct cover.
static void hardCoverStopsAtLimit() {
    Func f;
    f.vars = "ABCDEF";
    f.table = 0;
    for (int r = 0; r < 64; ++r) {
        int ones = 0;
        for (int b = 0; b < 6; ++b) ones += (r >> b) & 1;
        if (ones == 2 || ones == 3) f.table |= 1ULL << r;
    }
    bool exact = true;
    uint64_t rebuilt = 0;
    for (const Implicant& t : minimize(f, &exact))
        for (int r = 0; r < 64; ++r)
            if ((r & ~t.dontCare) == t.value) rebuilt |= 1ULL << r;
    CHECK(!exact);
    CHECK_EQ(rebuilt, f.table);
}

static void deepNestingIsAnError() {
    std::string deep = std::string(300, '(') + "A" + std::string(300, ')');
    bool threw = false;
    try {
        parse(deep);
    } catch (const ParseError&) {
        threw = true;
    }
    CHECK(threw);
    CHECK(same(std::string(200, '(') + "A" + std::string(200, ')'), "A"));
}

int main() {
    hardCoverStopsAtLimit();
    deepNestingIsAnError();
    parserPrecedence();
    juxtaposition();
    errorColumns();
    truthTables();
    identities();
    canonicalForms();
    simplification();
    randomSixVariableFunctions();
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
