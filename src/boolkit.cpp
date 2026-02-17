#include "boolkit.h"

#include <algorithm>
#include <climits>

namespace boolkit {

namespace {

const char* kSigma = "\xCE\xA3"; // UTF-8 for the summation sign
const char* kPi = "\xCE\xA0";    // UTF-8 for the product sign

uint64_t fullMask(int n) { return n == kMaxVars ? ~0ULL : (1ULL << (1 << n)) - 1; }

// Truth table of the i-th variable on its own.
uint64_t varMask(int i, int n) {
    uint64_t m = 0;
    for (int r = 0; r < (1 << n); ++r)
        if ((r >> (n - 1 - i)) & 1) m |= 1ULL << r;
    return m;
}

bool isVar(char c) { return c >= 'A' && c <= 'Z'; }

// Recursive descent, one function per precedence level: OR < XOR < AND < NOT.
// Every value is a whole truth table, so AND is & on 64-bit masks and so on.
struct Parser {
    const std::string& s;
    const std::string& vars;
    size_t pos = 0;
    uint64_t full;
    int depth = 0; // nesting of '(' and prefix NOT; capped so deep input errors instead of overflowing the stack

    char peek() {
        while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) ++pos;
        return pos < s.size() ? s[pos] : '\0';
    }
    [[noreturn]] void fail(const std::string& msg) {
        throw ParseError(static_cast<int>(pos) + 1, s, msg);
    }

    uint64_t orExpr() {
        uint64_t v = xorExpr();
        while (peek() == '+' || peek() == '|') {
            ++pos;
            v |= xorExpr();
        }
        return v;
    }
    uint64_t xorExpr() {
        uint64_t v = andExpr();
        while (peek() == '^') {
            ++pos;
            v ^= andExpr();
        }
        return v;
    }
    // AB means A*B: anything that can start a factor right after a factor is an AND.
    static bool startsFactor(char c) {
        return isVar(c) || c == '(' || c == '!' || c == '~' || c == '0' || c == '1';
    }
    uint64_t andExpr() {
        uint64_t v = unary();
        for (;;) {
            char c = peek();
            if (c == '*' || c == '.' || c == '&') {
                ++pos;
                v &= unary();
            } else if (startsFactor(c)) {
                v &= unary();
            } else {
                return v;
            }
        }
    }
    uint64_t unary() {
        char c = peek();
        if (c == '!' || c == '~') {
            ++pos;
            enter();
            uint64_t v = ~unary() & full;
            --depth;
            return v;
        }
        uint64_t v = primary();
        while (peek() == '\'') {
            ++pos;
            v = ~v & full;
        }
        return v;
    }
    void enter() {
        if (++depth > 256) fail("nesting too deep, the limit is 256");
    }
    uint64_t primary() {
        char c = peek();
        if (c == '0' || c == '1') {
            ++pos;
            return c == '1' ? full : 0;
        }
        if (isVar(c)) {
            ++pos;
            return varMask(static_cast<int>(vars.find(c)), static_cast<int>(vars.size()));
        }
        if (c == '(') {
            size_t open = pos++;
            enter();
            uint64_t v = orExpr();
            --depth;
            char close = peek();
            if (close == '\0') throw ParseError(static_cast<int>(open) + 1, s, "this '(' is never closed");
            if (close != ')') fail(std::string("expected ')' but found '") + close + "'");
            ++pos;
            return v;
        }
        if (c == '\0') fail("expression ends too early, expected a variable, 0, 1 or '('");
        if (c >= 'a' && c <= 'z') fail(std::string("lowercase '") + c + "', variables are A-Z");
        fail(std::string("unexpected '") + c + "'");
    }
};

int literals(const Implicant& t, int n) {
    int count = 0;
    for (int i = 0; i < n; ++i)
        if (!((t.dontCare >> i) & 1)) ++count;
    return count;
}

bool covers(const Implicant& t, int m) { return (m & ~t.dontCare) == t.value; }

// Quine-McCluskey step 1: merge terms that differ in one bit until nothing merges.
// Whatever never merged is a prime implicant.
std::vector<Implicant> primeImplicants(const Func& f) {
    std::vector<Implicant> cur, primes;
    for (int r = 0; r < f.rows(); ++r)
        if (f.at(r)) cur.push_back({r, 0});
    while (!cur.empty()) {
        std::vector<bool> used(cur.size(), false);
        std::vector<Implicant> next;
        for (size_t i = 0; i < cur.size(); ++i) {
            for (size_t j = i + 1; j < cur.size(); ++j) {
                int diff = cur[i].value ^ cur[j].value;
                if (cur[i].dontCare != cur[j].dontCare || diff == 0 || (diff & (diff - 1))) continue;
                used[i] = used[j] = true;
                Implicant merged{cur[i].value & ~diff, cur[i].dontCare | diff};
                bool seen = std::any_of(next.begin(), next.end(), [&](const Implicant& t) {
                    return t.value == merged.value && t.dontCare == merged.dontCare;
                });
                if (!seen) next.push_back(merged);
            }
        }
        for (size_t i = 0; i < cur.size(); ++i)
            if (!used[i]) primes.push_back(cur[i]);
        cur = next;
    }
    return primes;
}

// Quine-McCluskey step 2: pick the fewest primes that cover every minterm
// (ties broken by fewest literals). Branch and bound: take the uncovered minterm
// with the fewest covering primes and try each of them. Essential primes fall out
// on their own because their minterms have only one choice.
// shortcut: exact search is exponential; some 6-variable functions (e.g. "exactly
// 2 or 3 of A..F") have 60 primes and never finish, so the search stops after
// kNodeLimit calls and keeps the best cover found so far (still correct, maybe not
// minimal). Switch to Petrick's method with better bounds if exact answers matter there.
constexpr long kNodeLimit = 1000000;
struct Cover {
    const std::vector<int>& minterms;
    const std::vector<Implicant>& primes;
    int n;
    std::vector<int> pick, best;
    int bestTerms = INT_MAX, bestLits = INT_MAX;
    long nodes = 0;
    bool cutOff = false;

    void run(int lits) {
        // The first path down always reaches a full cover, so `best` is never empty.
        if (++nodes > kNodeLimit && !best.empty()) {
            cutOff = true;
            return;
        }
        int target = -1, fewest = INT_MAX;
        for (int m : minterms) {
            bool done = std::any_of(pick.begin(), pick.end(), [&](int p) { return covers(primes[p], m); });
            if (done) continue;
            int choices = 0;
            for (const Implicant& p : primes) choices += covers(p, m);
            if (choices < fewest) {
                fewest = choices;
                target = m;
            }
        }
        int terms = static_cast<int>(pick.size());
        if (target < 0) {
            if (terms < bestTerms || (terms == bestTerms && lits < bestLits)) {
                best = pick;
                bestTerms = terms;
                bestLits = lits;
            }
            return;
        }
        if (terms + 1 > bestTerms) return; // one more term already loses
        for (int p = 0; p < static_cast<int>(primes.size()); ++p) {
            if (!covers(primes[p], target)) continue;
            pick.push_back(p);
            run(lits + literals(primes[p], n));
            pick.pop_back();
        }
    }
};

std::string varList(const Func& f) {
    std::string out = "F";
    if (f.n() == 0) return out;
    out += "(";
    for (int i = 0; i < f.n(); ++i) out += (i ? "," : "") + std::string(1, f.vars[i]);
    return out + ")";
}

std::string numberList(const Func& f, bool want) {
    std::string out;
    for (int r = 0; r < f.rows(); ++r)
        if (f.at(r) == want) out += (out.empty() ? "" : ",") + std::to_string(r);
    return out;
}

} // namespace

std::string collectVars(const std::string& expr, std::string vars) {
    for (size_t k = 0; k < expr.size(); ++k) {
        char c = expr[k];
        if (!isVar(c) || vars.find(c) != std::string::npos) continue;
        if (static_cast<int>(vars.size()) == kMaxVars)
            throw ParseError(static_cast<int>(k) + 1, expr, "too many variables, the limit is 6");
        vars += c;
    }
    std::sort(vars.begin(), vars.end());
    return vars;
}

Func parse(const std::string& expr) { return parse(expr, collectVars(expr)); }

Func parse(const std::string& expr, const std::string& vars) {
    Parser p{expr, vars, 0, fullMask(static_cast<int>(vars.size()))};
    Func f;
    f.vars = vars;
    f.table = p.orExpr();
    char c = p.peek();
    if (c == ')') p.fail("')' has no matching '('");
    if (c != '\0') {
        if (c >= 'a' && c <= 'z') p.fail(std::string("lowercase '") + c + "', variables are A-Z");
        p.fail(std::string("unexpected '") + c + "'");
    }
    return f;
}

std::vector<Implicant> minimize(const Func& f, bool* exact) {
    std::vector<int> minterms;
    for (int r = 0; r < f.rows(); ++r)
        if (f.at(r)) minterms.push_back(r);
    std::vector<Implicant> primes = primeImplicants(f);
    Cover cover{minterms, primes, f.n(), {}, {}};
    cover.run(0);
    if (exact) *exact = !cover.cutOff;

    std::vector<Implicant> out;
    for (int p : cover.best) out.push_back(primes[p]);
    // Short terms first, then alphabetical, so output is stable.
    std::sort(out.begin(), out.end(), [&](const Implicant& a, const Implicant& b) {
        int la = literals(a, f.n()), lb = literals(b, f.n());
        if (la != lb) return la < lb;
        return termString(a, f.vars) < termString(b, f.vars);
    });
    return out;
}

std::string termString(const Implicant& t, const std::string& vars) {
    int n = static_cast<int>(vars.size());
    std::string out;
    for (int i = 0; i < n; ++i) {
        int bit = 1 << (n - 1 - i);
        if (t.dontCare & bit) continue;
        out += vars[i];
        if (!(t.value & bit)) out += '\'';
    }
    return out.empty() ? "1" : out;
}

std::string truthTable(const Func& f) {
    std::string out;
    for (char v : f.vars) out += std::string(1, v) + " ";
    out += "| F\n" + std::string(2 * f.n(), '-') + "+--\n";
    for (int r = 0; r < f.rows(); ++r) {
        for (int i = 0; i < f.n(); ++i) out += ((r >> (f.n() - 1 - i)) & 1) ? "1 " : "0 ";
        out += f.at(r) ? "| 1\n" : "| 0\n";
    }
    return out;
}

std::string equiv(const std::string& expr1, const std::string& expr2) {
    // Both sides need the same variables, so "A" and "A+BB'" compare over A and B.
    std::string vars = collectVars(expr2, collectVars(expr1));
    Func a = parse(expr1, vars), b = parse(expr2, vars);
    for (int r = 0; r < a.rows(); ++r) {
        if (a.at(r) == b.at(r)) continue;
        std::string row;
        for (int i = 0; i < a.n(); ++i)
            row += std::string(1, vars[i]) + "=" + (((r >> (a.n() - 1 - i)) & 1) ? "1 " : "0 ");
        return "NOT EQUIVALENT\ncounterexample: " + row + "-> first = " + (a.at(r) ? "1" : "0") +
               ", second = " + (b.at(r) ? "1" : "0");
    }
    return "EQUIVALENT";
}

std::string sop(const Func& f) {
    std::string terms;
    for (int r = 0; r < f.rows(); ++r)
        if (f.at(r)) terms += (terms.empty() ? "" : " + ") + termString({r, 0}, f.vars);
    return varList(f) + " = " + kSigma + "m(" + numberList(f, true) + ")\nF = " + (terms.empty() ? "0" : terms);
}

std::string pos(const Func& f) {
    std::string terms;
    for (int r = 0; r < f.rows(); ++r) {
        if (f.at(r)) continue;
        // Maxterm r is 0 only on row r: a variable that is 1 in that row appears complemented.
        std::string sum;
        for (int i = 0; i < f.n(); ++i) {
            sum += (i ? "+" : "") + std::string(1, f.vars[i]);
            if ((r >> (f.n() - 1 - i)) & 1) sum += '\'';
        }
        terms += sum.empty() ? "0" : "(" + sum + ")"; // no variables: the constant 0
    }
    return varList(f) + " = " + kPi + "M(" + numberList(f, false) + ")\nF = " + (terms.empty() ? "1" : terms);
}

std::string simplify(const Func& f) {
    bool exact = true;
    std::vector<Implicant> terms = minimize(f, &exact);
    if (terms.empty()) return "F = 0";
    std::string out;
    for (const Implicant& t : terms) out += (out.empty() ? "" : " + ") + termString(t, f.vars);
    return "F = " + out + (exact ? "" : "\n(search limit reached: correct, but may not be minimal)");
}

} // namespace boolkit
