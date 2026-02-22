# boolkit

[![tests](https://github.com/afnanamirruddin/boolkit/actions/workflows/tests.yml/badge.svg)](https://github.com/afnanamirruddin/boolkit/actions/workflows/tests.yml)

A small command-line toolkit for Boolean algebra. It prints truth tables, checks whether two expressions are equal, writes the canonical sum-of-minterms and product-of-maxterms forms, and simplifies an expression to a minimal sum of products with the Quine-McCluskey method. Plain C++17, no dependencies.

## Sample session

```text
$ boolkit table "A'B + AB'"
A B | F
----+--
0 0 | 0
0 1 | 1
1 0 | 1
1 1 | 0

$ boolkit equiv "(A+B)'" "A'B'"
EQUIVALENT

$ boolkit equiv "A+B" "A^B"
NOT EQUIVALENT
counterexample: A=1 B=1 -> first = 1, second = 0

$ boolkit sop "A + BC"
F(A,B,C) = Σm(3,4,5,6,7)
F = A'BC + AB'C' + AB'C + ABC' + ABC

$ boolkit pos "A + BC"
F(A,B,C) = ΠM(0,1,2)
F = (A+B+C)(A+B+C')(A+B'+C)

$ boolkit simplify "AB + A'C + BC + A'B'C"
F = A'C + AB

$ boolkit simplify "B(A+C) + B'C + A'BC'"
F = B + C

$ boolkit table "(A+B"
error at column 1: this '(' is never closed
  (A+B
  ^
```

Exit codes: 0 for success (and for `equiv` when the expressions match), 1 when `equiv` finds a difference, 2 for bad input or usage.

## Grammar

| Meaning  | Write as                          | Example         |
|----------|-----------------------------------|-----------------|
| Variable | one capital letter `A`-`Z`        | `A`, `Q`        |
| Constant | `0`, `1`                          | `A + 0`         |
| NOT      | postfix `'`, or prefix `!` or `~` | `A'`, `!A`, `(AB)'` |
| AND      | `*`, `.`, `&` or nothing          | `A*B`, `AB`, `A(B+C)` |
| XOR      | `^`                               | `A ^ B`         |
| OR       | `+` or `\|`                       | `A + B`         |
| Grouping | `(` `)`                           | `(A+B)(A+C)`    |

Precedence from tightest to loosest: NOT, AND, XOR, OR. So `A + BC` is `A + (B*C)` and `A ^ BC` is `A ^ (B*C)`. A postfix `'` applies to the single factor before it: `AB'` is `A(B')`. Spaces are ignored. At most 6 different variables per expression.

## Build and run

Windows: open the "x64 Native Tools Command Prompt for VS" (or run `vcvars64.bat`), then:

```text
cmake -B build
cmake --build build --config Release
build\Release\boolkit.exe simplify "AB + AB'"
```

Linux:

```sh
cmake -B build
cmake --build build
./build/boolkit simplify "AB + AB'"
```

Quote the expression so the shell leaves `'`, `!`, `|` and `*` alone. In bash use double quotes; `!` inside double quotes may trigger history expansion in an interactive shell, so prefer `'` or `~` for NOT there.

## Tests

```sh
ctest --test-dir build --output-on-failure            # Linux
ctest --test-dir build -C Release --output-on-failure # Windows (Visual Studio generator)
```

`tests/tests.cpp` is a plain test runner with its own `CHECK` macro. It covers operator precedence and juxtaposition, error columns, hand-checked truth tables for AND, OR, XOR and NOT, De Morgan, absorption and consensus identities, canonical form strings, simplification cases checked for both the exact result and the term count, and 200 random 6-variable functions whose minimized form must rebuild the original table.

## How it works

- **Truth tables as numbers.** With at most 6 variables there are at most 64 rows, so a whole truth table fits in one 64-bit integer: bit `r` is the output for row `r`. The parser evaluates every subexpression straight into such a number, so AND is `&`, OR is `|`, XOR is `^` and NOT is `~` masked to the row count.
- **Parser.** Recursive descent with one function per precedence level. If a factor is directly followed by something that can start another factor (a letter, `(`, `!`, `~`, `0`, `1`), it is an AND. Errors carry the 1-based column of the problem.
- **Canonical forms.** Rows where the output is 1 are the minterms; rows where it is 0 are the maxterms.
- **Simplify.** Quine-McCluskey: merge terms that differ in one variable until nothing merges, which leaves the prime implicants. Then a small branch-and-bound search picks the fewest primes that cover every minterm, with fewer literals as the tie-breaker.

## Limitations

- At most 6 variables, and variables are single capital letters.
- The minimal cover search is exact but exponential. A few symmetric 6-variable functions (for example "exactly 2 or 3 of A to F") would take hours, so the search stops after one million steps and prints the best cover so far with a note that it may not be minimal. The result is always correct.
- `simplify` gives one minimal sum of products. When several minimal answers exist it prints just one, and it does not produce a minimal product of sums.
- No don't-care inputs.

## License

© Afnan Amirruddin. All rights reserved. Shared for viewing and learning.
