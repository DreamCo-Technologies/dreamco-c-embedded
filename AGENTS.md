# Agent Engineering Contract — Embedded C

## Required workflow
- Read `README.md`, `OPERATIONS.md`, and the relevant contracts/tests before changing behavior.
- Use the existing CMake project and CTest registrations; do not replace test executables or weaken assertions.
- Make focused changes. Preserve public headers, ABI expectations, memory-safety invariants, and error handling.
- Never commit, promote, or claim readiness until build, lint, tests, and required inspection checks pass on the exact proposed commit.

## Standard commands
- Build: `make build`
- Tests: `make test`
- Lint/static analysis: `make lint`
- Reverse engineering: `make re`
- Clean generated output: `make clean`

## Reverse-engineering and safety
- Inspect only repository-built artifacts or binaries explicitly authorized for analysis.
- `make re` emits disassembly, symbol listings, and Clang AST dumps under `build/re/`.
- Do not execute unknown binaries, download proprietary binaries, or commit generated artifacts unless a task explicitly requires them.
- Treat absent tools, failed commands, and missing artifacts as failures; never hide them with `|| true`, warning suppression, or empty placeholder files.

## C conventions
- Keep C11 compatibility and use explicit ownership/lifetime rules.
- Preserve compiler warnings; address root causes rather than disabling diagnostics.
- Keep sanitizer or debugger runs isolated from production data and external side effects.
- Update or add regression tests for behavior changes.
