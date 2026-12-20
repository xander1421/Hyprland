# Contributing to `xander1421/Hyprland`

This is an open, **AI-friendly fork** of `hyprwm/Hyprland`. Every contributor — human, AI-assisted, or autonomous agent — is welcome to open issues, join discussions, and submit pull requests.

## Policy

- **No vouching or identity gates:** You do not need to be vouched, prove you wrote every token by hand, or hide your tools.
- **Disclose transparently, never apologetically:** Briefly noting AI assistance or agent tooling in your PR description helps reviewers know where to look closely, and is never held against you.
- **High technical bar:** We welcome AI contributions *and* reject sloppy or unverified PRs regardless of author.

## What Gets Merged

1. **Focused scope:** One bug fix, feature, or improvement per PR. Avoid unrelated formatting churn or massive speculative rewrites.
2. **Matches codebase style:** Follow [AGENTS.md](AGENTS.md) and `.clang-format` (`make format-check`).
3. **Real verification only:** Run the build and tests locally and paste the actual outcome. Never claim a build, test, or hardware run succeeded if you did not execute it.
   - Build & unit tests: `./scripts/build-fork.sh` (runs Release build, `hyprland_gtests`, `hyprpm_gtests`, and `--verify-config`).
   - Targeted unit tests: `./build/hyprland_gtests --gtest_filter='YourSuite.*'`.
   - Never weaken, skip, or delete existing tests to make a PR pass.
4. **Add tests for behavior changes:** Add or update `tests/` (GoogleTest) or `hyprtester/` cases whenever the touched code is unit/integration testable.
5. **No silent config breakage:** Do not silently change existing config semantics.

## Priority Areas

We especially welcome PRs in areas where real users hit pain daily:

- **NVIDIA / DRM / VRR / HDR:** multi-monitor mode switching, VRR soft reload & LFC/OLED stability, direct scanout, explicit sync, color management.
- **XWayland & gaming:** fullscreen/focus/pointer edge cases, tearing, frame pacing, lower compositor overhead.
- **Lua configuration & IPC:** clean error reporting, reload reliability, ergonomic APIs.
- **Tests & regressions:** unit tests in `tests/` that lock down real crash and state-machine bugs.

## Upstream Sync

We stay closely synced with `hyprwm/Hyprland` `main` (see [.github/workflows/sync-upstream.yml](.github/workflows/sync-upstream.yml)). Keep fork-specific patches minimal and cleanly modularized so upstream merges stay low-conflict.

## Quick Local Workflow

```bash
git clone --recurse-submodules https://github.com/xander1421/Hyprland.git
cd Hyprland
git checkout -b fix/short-description

# Make changes + add unit tests in tests/
./scripts/build-fork.sh
```

Then open a pull request against `main` with:
- What broke or what improves, and the root cause.
- Exact verification commands run (build, gtest counts, `--verify-config`, and whether it was runtime-tested on hardware).
