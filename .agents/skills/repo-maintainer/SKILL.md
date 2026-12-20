---
name: repo-maintainer
description: >-
  REPO-maintainer runbook tuned for xander1421/Hyprland (AI-friendly, upstream-tracking
  Hyprland fork). Use when acting as repository maintainer: syncing upstream/main,
  triaging/reviewing/merging issues or PRs, verifying Release builds/gtests/configs,
  checking running vs maintained Hyprland, updating Arch PKGBUILD or docs, or auditing
  Actions, branches, and releases.
---

# REPO-maintainer (`xander1421/Hyprland`)

Maintainer runbook for this AI-friendly fork of `hyprwm/Hyprland`, distilling need-first PR review, strict verification, respectful contributor replies, and safe long-lived fork syncing.

## 1. Repo Coordinates & Invariants

- **Remotes:** `origin` = `https://github.com/xander1421/Hyprland.git` (`main`); `upstream` = `https://github.com/hyprwm/Hyprland.git` (`main`).
- **Policy:** Human, AI-assisted, and autonomous PRs are equally welcome — **AI-friendly ≠ AI-slop**. Zero vouching or human-only attestation. Judge strictly on working code, tests, style ([AGENTS.md](../../../AGENTS.md)), and real verification.
- **Gatekeeper files that MUST stay deleted** (mirror `.github/workflows/sync-upstream.yml` `GATEKEEPER_REMOVALS`):
  - `.github/workflows/vouch-prs.yml`, `.github/workflows/vouch-issues.yml`, `.github/workflows/discussion_moderation.yml`, `.github/workflows/codeownersplus.yml`
  - `.github/vouch_pr_message.md`, `.github/vouch_issue_message.md`, `.codeowners`, `codeowners.toml`
- **Fork-owned files to preserve & protect on every sync:**
  - Policy & docs: `AGENTS.md`, `CONTRIBUTING.md`, `README.md`, `.gitignore` (`!packaging/arch/PKGBUILD`), `.github/{ISSUE_TEMPLATE,DISCUSSION_TEMPLATE,pull_request_template.md}`, `.github/workflows/sync-upstream.yml`, `.agents/skills/repo-maintainer/`
  - Build & packaging: `scripts/build-fork.sh`, `packaging/arch/PKGBUILD`
  - Code & regression tests:
    - `src/config/shared/monitor/MonitorRule.cpp`, `src/config/shared/monitor/MonitorRuleManager.cpp`, `tests/config/shared/MonitorRule.cpp` (PR #1 VRR soft reload + PR #6 `ensureVRR()` null-window guard)
    - `src/layout/space/Space.cpp`, `tests/layout/Space.cpp` (PR #3 null-monitor recalculate guard + regression suite)
- **Hard guardrails:**
  - Never fabricate build, test, or live-hardware outcomes; distinguish compiled vs unit-tested vs runtime-verified on display.
  - Never weaken, skip, or delete existing tests to force green.
  - Never bypass pre-tool/CI security gates (e.g., Assay `ASY-005` on `.github/workflows/*`). When human push, `sudo`, or GitHub UI action is required, stop and hand over the exact command/URL.
  - Never execute untrusted external PR code locally before reading the diff.

## 2. Mode & Authority Matrix

Pick the narrowest mode matching the request:

- **Review / Triage** (default for a named issue or PR): read-only. Inspect live remote state (`gh pr view/diff`, `gh issue view`), never substitute local checkout. No remote comments/labels/closes without task authority.
- **Local Fix / Sync:** edit, build, format-check, and test locally. Prefer a temporary `git worktree` off `origin/main` for small/docs PRs so `build/` object mtimes stay warm.
- **Land / Ship:** [AGENTS.md](../../../AGENTS.md) permits solo-maintainer PR self-merge and direct pushes to `main`. Verify `git diff`, tests, `clang-format`, and Assay before pushing. Never overwrite `/usr/bin/Hyprland` without explicit install intent.

## 3. Workflow A — Issue & PR Triage (Need-First)

1. **Inspect exact remote target:**
   ```bash
   gh pr view <N> -R xander1421/Hyprland --json number,title,state,body,author,baseRefName,headRefName,headRefOid,files,comments,reviews,maintainerCanModify
   gh pr diff <N> -R xander1421/Hyprland
   ```
2. **State the claim in one falsifiable sentence** (separate reported symptom from proposed mechanism).
3. **Assign `Need status` BEFORE code-style nitpicks:**
   - `Demonstrated` — concrete repro, real crash/regression, compatibility gap, or broad invariant with real impact.
   - `Plausible but unproven` — needs repro or evidence before merge.
   - `Already covered` — supported config/workflow already solves it.
   - `Unsupported` — out of scope or wrong architectural layer.
   - Only `Demonstrated` may receive `Merge-worthy`.
4. **Evaluate four technical axes:**
   - **Root cause vs band-aid:** fix the owning invariant and check sibling callers.
   - **Style & contracts:** [AGENTS.md](../../../AGENTS.md) C++26 rules (`SP<>`/`WP<>`/`UP<>`, `sc<>`/`rc<>`/`cc<>`, no `using namespace std;`, no uninitialized primitives, no anonymous `namespace {}` for local helpers) and `clang-format --dry-run --Werror`.
   - **Compatibility:** no silent breakage of existing Lua configs (`--verify-config`).
   - **Tests:** unit tests in `tests/` (or `hyprtester/`) for testable behavior; verify tests actually exercise the bug path.
5. **Lead with `Preliminary assessment`** while evidence is pending; **`Maintainer decision`** only when concluded.
6. **Declining or requesting changes (1–3 sentences when possible):**
   - Validate contributor effort (human or AI), explain *why* (root cause / architectural tradeoff), state one clear decision, and offer a path forward.

## 4. Workflow B — Upstream Sync (`upstream/main` → `origin/main`)

1. **Fetch cleanly (shallow-safe, never pollute fork tag namespace with `--tags`):**
   ```bash
   git fetch origin --prune
   git fetch upstream --shallow-since="$(date -d '30 days ago' +%Y-%m-%d)"
   git rev-list --left-right --count origin/main...upstream/main
   ```
2. **Pre-flight conflict & dependency check:**
   ```bash
   git merge-tree --write-tree --name-only main upstream/main
   git diff --name-status origin/main..upstream/main -- \
     '.github/' 'CMakeLists.txt' 'VERSION' \
     'src/config/shared/monitor/' 'src/layout/space/' 'tests/config/shared/' 'tests/layout/'
   ```
   - Watch `CMakeLists.txt` for `*_MINIMUM_VERSION` or `GLAZE_VERSION` bumps (update `scripts/build-fork.sh` and `packaging/arch/PKGBUILD` if they change).
3. **Merge & preserve fork deletions:**
   ```bash
   git checkout -B chore/sync-upstream origin/main
   git merge --no-commit --no-ff upstream/main || true
   for f in .github/workflows/vouch-prs.yml .github/workflows/vouch-issues.yml \
            .github/workflows/discussion_moderation.yml .github/workflows/codeownersplus.yml \
            .github/vouch_pr_message.md .github/vouch_issue_message.md .codeowners codeowners.toml; do
     git status --porcelain -- "$f" | grep -qE '^(UD|DU|UU|DD|AU|UA|AA) ' && git rm -f -- "$f" || true
   done
   git diff --name-only --diff-filter=U   # resolve any remaining code conflicts carefully
   git commit -m "chore/sync: merge upstream main ($(git rev-parse --short upstream/main))"
   ```
4. **Verify gatekeepers stay absent & inspect fork delta:**
   ```bash
   git diff --stat upstream/main..HEAD
   ```
5. **Run the full local verification gate:**
   ```bash
   ./scripts/build-fork.sh
   clang-format --dry-run --Werror src/config/shared/monitor/MonitorRule.cpp \
     src/config/shared/monitor/MonitorRuleManager.cpp src/layout/space/Space.cpp \
     tests/config/shared/MonitorRule.cpp tests/layout/Space.cpp
   assay check --repo . --base origin/main --head HEAD
   ```
6. **Land:**
   - If Assay passes: push branch, open PR with verified build/test counts, merge, and update local `main`.
   - If Assay blocks ONLY on `ASY-005` for upstream `.github/workflows/*` edits: fast-forward local `main` with zero `build/` mtime churn (`git branch -f main HEAD && git checkout main && git branch -d chore/sync-upstream`) and give the user `cd ~/Projects/Hyprland && git push origin main`.

## 5. Workflow C — Running Version, Packaging & Repo Health

- **Compare running vs fork binary:**
  ```bash
  which Hyprland && hyprctl version
  pacman -Qi hyprland | grep -E '^(Version|Packager|Build Date|Install Date)'
  ./build/Hyprland --version
  ```
- **Switch host to fork safely:** `./scripts/build-fork.sh --skip-tests --install` (installs to `/usr/local`, adds `libhyprtoolkit-lua` + `/etc/ld.so.conf.d/local-hyprland.conf` + `ldconfig`, preserves `/usr/bin/Hyprland`, and creates a `Hyprland (distro fallback)` SDDM session) — OR `cd packaging/arch && makepkg -si`.
- **Validate Arch PKGBUILD on dependency/version changes:**
  ```bash
  bash -n packaging/arch/PKGBUILD
  (cd packaging/arch && makepkg --printsrcinfo >/dev/null)
  ```
- **GitHub hygiene:**
  - Verify `delete_branch_on_merge: true`, prune merged branches, check Actions (`gh run list -R xander1421/Hyprland --limit 5`), and keep `README.md`'s **What's Different From Upstream** table aligned with merged fork PRs.
  - Namespace fork releases/tags as `v<VERSION>-fork.<N>` so they never collide with upstream tags.
