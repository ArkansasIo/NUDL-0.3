# Changelog

## Unreleased — NUDL 0.3 development

### nudlc 0.3.1 — working language + standalone IDE (2026-12-28)
- Fixed `print` parsing so hello-world runs; added `--run/--check/-e`/stdin/`--tokens/--help/--version`.
- Lexer/parser/interpreter: logical and compound operators, for-in, break/continue, index/member/method calls, structs, schema/data with validation/defaults/`where`, arrays and string builtins, scopes, const enforcement, recursion and step guards, clear runtime errors.
- Code generation verified executing for C++, Python, and JavaScript; other registered targets honestly report not implemented.
- Added runnable stdlib, language tests (ctest 4/4, every example runs), `run-examples.sh`, and single-file browser IDE `ide.html` with `ide.test.mjs` (9/9).
- Known limits: types parsed, not statically type-checked; no module/package system yet; `where`/regex interpreter-only.

### Native compiler
- Hardened parser token access at end-of-input and changed failed expectations to report diagnostics without advancing arbitrarily.
- Added simple variable assignment statements to the native AST, parser, interpreter, and C++ emitter.
- Improved C++ string-literal escaping for backslashes, quotes, and control characters.
- Added lexer decoding for carriage returns and escaped characters.
- Expanded native regression tests for string escaping, assignment, while loops, and else-branch output.
- Added cross-platform CMake/CTest GitHub Actions workflow.

### Documentation
- Expanded the proposed specification and EBNF grammar.
- Added CLI, type-system, standard-library, diagnostics, interoperability, security, conformance, feature-status, roadmap, and contribution guides.
- Updated examples and clarified the difference between proposed syntax and the currently implemented native subset.

### Known limitations
- Native schema/data declarations, full static type checking, modules/imports, and most non-C++ backends remain unimplemented.
- Native and browser implementations do not yet share a conformance fixture suite.
- Automated builds and tests must be checked in GitHub Actions; code changes alone do not prove that CI passes.
