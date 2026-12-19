# Developing Simutrans in Claude Code on the web

This document describes how this fork is set up to be developed in
[Claude Code on the web](https://claude.ai/code), and how to compile and
test changes inside one of those remote sessions.

## What the session-start hook does

`.claude/hooks/session-start.sh`,
registered in `.claude/settings.json`,
runs when a remote Claude Code session starts or resumes in this repo.
It installs the build dependencies with `apt-get`
and configures a headless Debug CMake build dir at `build/`,
compiled with clang;
the hook itself lists the packages
and says why the build is headless and uses clang.
Outside the remote container it does nothing.

The hook is synchronous:
the session waits for apt and the CMake configure step,
so `cmake --build` works from the first command.

## Building

```sh
cmake --build build -j "$(nproc)"
```

The binary lands at `build/simutrans/simutrans`.
It draws nothing, as in CI;
`tools/a11y.py` names the SDL build it needs instead.

The Makefile-based build (`autoconf && ./configure && make`) also works
inside a remote session, but CMake is what the hook primes.

## Linting

The compile itself with `-Wall` / `-Wextra`
(set up in `cmake/SimutransCompileOptions.cmake`)
is the main lint pass.
The squirrel and other vendored sources emit many pre-existing
fall-through warnings;
only new ones in `src/simutrans/` matter.
`AGENTS.md` → "Working notes" covers the stricter makeobj flags CI uses
and `clang-tidy` for includes.

## Running automated tests

`tools/test.py` builds `build/`, sets up pak64 and the scenario,
and runs the suite;
its docstring says how to pick tests.
The run stops at the first failing test,
whose name and FATAL message end `simutrans/output.log`.
Triage leaves `tools/run-automated-tests.sh`, `tests/scenario.nut`
and `tests/test_helpers.nut` alone: CI runs them as they are.

CI builds with autoconf and clang under ASAN and UBSAN,
which catch bugs the Debug build in `build/` does not.
To reproduce it, run the steps of `.github/workflows/run-tests.yml`
from "Configure Simutrans Build" to "Run tests" at the repo root,
with `GITHUB_WORKSPACE` set to it.
`tools/test.py` replaces the `./sim` that build leaves
with a link to `build/`.

### Getting a stack trace when a test crashes

`dbg->fatal` writes its own message and then calls `abort()`.  ASAN's
`print_stacktrace=1` does **not** backtrace user-triggered `abort()`
(it only prints stacks for ASAN's own findings: heap-use-after-free,
stack-buffer-overflow, etc.) — so when a fatal fires in normal code
paths, the log shows the message but no caller frames.  Workarounds,
in increasing order of intrusion:

1. **Grep the source.**  The fatal message usually identifies the
   site (function name, coords).  For the hex-port shim sites,
   `grep -rn "lookup_hgt(" src/simutrans/` lists the candidates.
2. **Add `__builtin_trap()` next to the fatal.**  `__builtin_trap`
   raises SIGILL, which ASAN's signal handler does backtrace.  Drop
   it in temporarily during triage; remove before commit.
3. **Call `__sanitizer_print_stack_trace()`** from `<sanitizer/common_interface_defs.h>`.
   Cleaner than (2) — prints the stack and lets the fatal proceed
   normally.  Also temporary; not something to ship.

UBSAN findings (signed overflow, null deref, etc.) **do** print stacks
in `output.log` — that path is fine.
