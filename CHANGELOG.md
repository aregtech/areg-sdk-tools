# Changelog

All notable changes to Lusan are listed here. Versions follow [Semantic Versioning](https://semver.org).

---

## [1.0.0] — 2026-12-xx

The first release of **Lusan**, the visual design and diagnostics tool of the [Areg SDK](https://github.com/aregtech/areg-sdk).

### ✨ Highlights

| Tool | What it does |
|---|---|
| 🧩 **Service Interface Designer** | Create and edit `.siml` service interfaces: data types, constants, attributes, requests, responses and broadcasts, validated while you type |
| 📦 **Data Type Designer** | Shared `.dtml` data-type documents, imported by service interfaces and state machines |
| 🔀 **State Machine Designer** | Draw hierarchical `.fsml` state machines: nesting, guards, prioritized transitions, timers, history, submachines, with continuous background validation |
| 📡 **Live Log Viewer** | Logs of many processes and machines through `logcollector`, filtered by scope, priority, thread and source; log priorities changed in running applications |
| 🗂️ **Offline Log Viewer** | Open saved `.sqlog` files, filter, search and measure timing |

Also included: workspaces that follow the file system, a Validation window with jump-to-element, light and dark themes, dockable panels.

### 🖥️ Platforms

| Tested in CI | Windows | Linux | macOS |
|---|---|---|---|
| Compiler | MSVC 2022 | GCC | Apple Clang |
| Qt | 6.8 | 6.4 and 6.8 | 6.11 |

Requires **Qt 6.4+**, **CMake 3.25+** and **Areg SDK 2.0.0** (fetched by the build if not installed).

### ⚠️ Known limitations

- Filtering a very large log (hundreds of thousands of entries) runs on the UI thread and can pause the window for a moment.
- Builds are not code-signed yet: Windows SmartScreen and macOS Gatekeeper may ask for confirmation on first start.
- No installer yet: build from sources, or use the archives attached to the release.

### 📄 License

Apache License 2.0. Qt (LGPLv3) and the Qt Advanced Docking System (LGPL-2.1) ship as shared libraries; their notices are in [`licenses/`](licenses/THIRD-PARTY-NOTICES.md).
