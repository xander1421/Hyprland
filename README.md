<div align = center>

<img src="https://raw.githubusercontent.com/hyprwm/Hyprland/main/assets/logo/header.svg" width="750" height="300" alt="banner">

<br>

[![Badge Workflow]][Workflow]
[![Badge License]][License]
![Badge Language]
[![Badge Pull Requests]][Pull Requests]
[![Badge Issues]][Issues]
[![Badge Discussions]][Discussions]
![Badge Hi Mom]<br>

<br>

Hyprland is a 100% independent, dynamic tiling Wayland compositor that doesn't sacrifice on its looks.

It provides the latest Wayland features, is highly customizable, has all the eyecandy, the most powerful plugins,
easy IPC, much more QoL stuff than other compositors and more...
<br>
<br>

> **AI-Friendly Fork (`xander1421/Hyprland`):** An open, upstream-tracking fork of `hyprwm/Hyprland` where **every contribution is judged strictly on working code, tests, and real-world impact** — never on whether a human, AI assistant, or autonomous agent wrote it. Zero vouching gates, zero human-only attestations, fast maintainer turnaround, and a strict engineering quality bar.

---

**[<kbd> <br> Install <br> </kbd>][Install]** 
**[<kbd> <br> What's Different <br> </kbd>][Differences]** 
**[<kbd> <br> Configure <br> </kbd>][Configure]** 
**[<kbd> <br> Contribute <br> </kbd>][Contribute]**

---

<br>

</div>

# What's Different From Upstream

This fork tracks `hyprwm/Hyprland` `main` while removing contributor gatekeeping and shipping targeted real-world fixes:

| Area | Change in `xander1421/Hyprland` | Reference |
|---|---|---|
| **Contribution policy** | Removed upstream vouching bots, anti-AI clauses, `CODEOWNERS` gates, and human-only attestation checkboxes. Human and AI contributions are equally welcome. | `0976d180`, `4310f246`, [CONTRIBUTING.md](CONTRIBUTING.md), [AGENTS.md](AGENTS.md) |
| **VRR soft reload & null-window guard** | `CMonitorRule::compare()` compares `m_vrr`, `CMonitorRuleManager::ensureMonitorStatus()` applies VRR + schedules a frame on soft reload (tested by `MonitorRule.vrrChangeIsASoftMismatch`), and `ensureVRR()` guards against null fullscreen window / rule applicator dereferences in modes 1–3. | PR #1 (`35775b4d`), PR #5 |
| **XWayland fullscreen crash guard** | `CSpace::recalculate()` skips layout recalculation when a workspace has lost its monitor instead of running algorithms on a null monitor (locked down by `Space` gtest suite). | PR #3 (`833185f2`), [tests/layout/Space.cpp](tests/layout/Space.cpp) |
| **Reproducible build & Arch package** | Self-contained `scripts/build-fork.sh` (bootstraps missing deps, runs gtests + `--verify-config`, safe `/usr/local` install with distro fallback) plus `packaging/arch/PKGBUILD` for `makepkg -si`. | [scripts/build-fork.sh](scripts/build-fork.sh), [packaging/arch/PKGBUILD](packaging/arch/PKGBUILD) |

# How We Run This Fork

**AI-friendly does not mean AI-slop.** We keep the door wide open on *who* contributes and hold the bar high on *what* merges:

- **No tribal gates:** Open an issue, discussion, or PR immediately — no vouching, no ban threats for using AI tools.
- **Evidence-only engineering:** PRs must compile cleanly, follow [AGENTS.md](AGENTS.md) C++26 style + `.clang-format`, include tests where testable, and report only verified build/test/hardware results.
- **Stay close to upstream:** Upstream `hyprwm/Hyprland` `main` is merged regularly via [sync-upstream.yml](.github/workflows/sync-upstream.yml) (preserving fork fixes and gatekeeper removals).
- **Focus areas:** NVIDIA / DRM / VRR / HDR stability, XWayland & fullscreen edge cases, frame pacing / latency, Lua config ergonomics, and test coverage.

# Install This Fork

Build, run unit tests (`hyprland_gtests` + `hyprpm_gtests`), and verify your config without touching system files:

```bash
git clone --recurse-submodules https://github.com/xander1421/Hyprland.git
cd Hyprland
./scripts/build-fork.sh
```

Install into `/usr/local` (leaves your distro `/usr/bin/Hyprland` untouched, installs `libhyprtoolkit-lua` + `/etc/ld.so.conf.d/local-hyprland.conf` if bootstrapped, and adds a **Hyprland (distro fallback)** SDDM session):

```bash
./scripts/build-fork.sh --install
```

Or install the whole fork stack (xander1421/aquamarine, pinned hyprtoolkit/hyprtoolkit-lua, this Hyprland) isolated in `/opt/hyprland-fork`. Binaries find their libraries via RUNPATH, no `ld.so.conf` change, so distro Hyprland and its `/usr/lib` libraries stay untouched. It adds **Hyprland fork** and **Hyprland fork (uwsm-managed)** SDDM sessions:

```bash
./scripts/build-opt.sh
sudo ./scripts/install-opt.sh
```

Use this path when the fork aquamarine differs from the distro one: both ship `libaquamarine.so.15` with different headers, so they must not share the loader cache.

Or build and install as an Arch / CachyOS package via `makepkg` (replaces distro `hyprland` cleanly through `pacman` and bundles `hyprtoolkit-lua`):

```bash
cd packaging/arch && makepkg -si
```

After logging back in, verify you are running this fork:

```bash
hyprctl version
```

For general Hyprland configuration and dependency lists, see the [Hyprland Wiki][Configure].

# Features

- All of the eyecandy: gradient borders, many types of blur, animations, glow, shadows and much more
- A lot of customization
- 100% independent, no wlroots, no libweston, no kwin, no mutter.
- Custom bezier and spring curves for the best animations
- Powerful plugin support
- Built-in plugin manager
- Tearing support for better gaming performance
- Easily expandable and readable codebase
- Fast and active development
- Not afraid to provide bleeding-edge features
- Config reloaded instantly upon saving
- Global keybinds passed to your apps of choice
- Tiling/pseudotiling/floating/fullscreen windows
- Special workspaces (scratchpads)
- Window groups (tabbed mode)
- Powerful window/monitor/layer rules
- Socket-based IPC
- Native IME and Input Panels Support
- Fully dynamic workspaces
- Extensive layout support
    - Dwindle
    - Scrolling
    - Master
    - Monocle
    - Custom layout with Lua
    - Custom layouts with plugins
- Per Workspace Layouts
- and much more...

<br>
<br>

<div align = center>

# Gallery

<br>

![Preview A]

<br>

![Preview B]

<br>

![Preview C]

<br>
<br>

</div>

# Contributing

All PRs, bug reports, issues, and discussions are welcome — human-written, AI-assisted, or AI-driven.

- Read [CONTRIBUTING.md](CONTRIBUTING.md) for the workflow, priority areas, and review checklist.
- Read [AGENTS.md](AGENTS.md) for C++ style rules, pointer/type conventions, and testing expectations.
- Join [Discussions][Discussions] for roadmap ideas, bug triage, or upstream sync proposals.

# Special Thanks

<br>

**[hyprwm/Hyprland]** - *Upstream project and core architecture*

**[wlroots]** - *For powering Hyprland in the past*

**[tinywl]** - *For showing how 2 do stuff*

**[Sway]** - *For showing how 2 do stuff the overkill way*

**[Vivarium]** - *For showing how 2 do stuff the simple way*

**[dwl]** - *For showing how 2 do stuff the hacky way*

**[Wayfire]** - *For showing how 2 do some graphics stuff*


<!----------------------------------------------------------------------------->

[Configure]: https://wiki.hypr.land/configuring/
[hyprwm/Hyprland]: https://github.com/hyprwm/Hyprland

[Pull Requests]: https://github.com/xander1421/Hyprland/pulls
[Issues]: https://github.com/xander1421/Hyprland/issues
[Discussions]: https://github.com/xander1421/Hyprland/discussions

[Contribute]: CONTRIBUTING.md
[Install]: #install-this-fork
[Differences]: #whats-different-from-upstream
[Workflow]: https://github.com/xander1421/Hyprland/actions/workflows/ci.yaml
[License]: LICENSE


<!----------------------------------{ Thanks }--------------------------------->

[Vivarium]: https://github.com/inclement/vivarium
[WlRoots]: https://gitlab.freedesktop.org/wlroots/wlroots
[Wayfire]: https://github.com/WayfireWM/wayfire
[TinyWl]: https://gitlab.freedesktop.org/wlroots/wlroots/-/blob/master/tinywl/tinywl.c
[Sway]: https://github.com/swaywm/sway
[DWL]: https://codeberg.org/dwl/dwl

<!----------------------------------{ Images }--------------------------------->

[Preview A]: ./assets/prev1.png
[Preview B]: ./assets/prev2.png
[Preview C]: ./assets/prev3.png


<!----------------------------------{ Badges }--------------------------------->

[Badge Workflow]: https://github.com/xander1421/Hyprland/actions/workflows/ci.yaml/badge.svg

[Badge Issues]: https://img.shields.io/github/issues/xander1421/Hyprland
[Badge Pull Requests]: https://img.shields.io/github/issues-pr/xander1421/Hyprland
[Badge Discussions]: https://img.shields.io/github/discussions/xander1421/Hyprland
[Badge Language]: https://img.shields.io/github/languages/top/xander1421/Hyprland
[Badge License]: https://img.shields.io/github/license/xander1421/Hyprland
[Badge Hi Mom]: https://img.shields.io/badge/Hi-mom!-ff69b4
