# Areg SDK Tools: *Lusan Application*

Lusan is the official UI toolset for the [Areg SDK](https://github.com/aregtech/areg-sdk).  
It is the primary development and diagnostics companion for building, debugging, and operating Areg-based distributed applications.

Areg is interface-centric by design. Lusan turns that model into a **concrete, visual, and controllable workflow** — from interface definition to runtime diagnostics.

<div align="center"><a href="./docs/images/lusan-state-machine.png"><img src="./docs/images/lusan-state-machine.png" alt="Lusan with the state machine of a traffic light: the workspace on the left, the state graph in the middle, the properties and the outline on the right, the validation findings below" width="900"/></a></div>

---

## Why Lusan Is Essential

Areg-based applications are inherently **distributed, multi-threaded, and multi-process**, often running across multiple machines.  
In such systems:

- Service interfaces define **runtime behavior**, not just APIs.
- Bugs are often **timing-dependent**, sometimes **non-reproducible** and **invisible** to traditional debuggers.
- Logs from a single process are meaningless without system-wide context.

**Lusan exists because developing Areg applications without it is inefficient, fragile, and error-prone.**

Lusan provides a unified visual workspace where developers can:

- **Design and reason about service interfaces before writing code**
- **Observe and control logging across multiple running processes and machines**
- **Analyze offline logs to debug failures and measure real performance**

Even when used *only* for logging, **Lusan still requires integration of the Areg library**.  
This is intentional: Areg’s logging system is tightly coupled with its runtime model and enables capabilities that generic log viewers cannot provide.

💡 **Use Lusan when:** developing or debugging any Areg-based system on Windows, Linux or macOS  
⚠️ **Do not use Lusan when:** working with non-Areg applications

> [!NOTE]
> Lusan is **not a general-purpose log viewer**. It relies on the Areg SDK’s built-in logging system. If your application does not use Areg’s communication engine, you must still integrate the Areg library and enable logging (while disabling unused features) to use Lusan.  
> **Example** of integrating Areg logging without using other Areg features: [**Areg Logging Only Example**](https://github.com/aregtech/areg-sdk/blob/master/examples/07_logging/src/main.cpp).

---

## Key Features

### 1. Visual Service Interface Designer

- Create and edit Areg service interface definition files (`.siml`)
- Visualize **data types, requests, responses, broadcasts, and attributes**
- Validate interface consistency before code generation

**This eliminates manual interface maintenance and prevents structural errors early.**

<div align="center"><a href="./docs/images/lusan-service-interface.png"><img src="./docs/images/lusan-service-interface.png" alt="The Methods page of a service interface: requests, responses and a broadcast with their parameters, and the details of the selected request" width="720"/></a></div>

Guide: [**Service Interface Designer**](https://github.com/aregtech/areg-sdk/blob/master/docs/wiki/06e-lusan-service-interface.md).

---

### 2. Visual Data Type Designer

- Keep shared data types (structures, enumerations, containers) in their own `.dtml` documents
- Import them into any service interface or state machine instead of declaring them twice
- The same live validation as the other designers

<div align="center"><a href="./docs/images/lusan-data-types.png"><img src="./docs/images/lusan-data-types.png" alt="A document of shared data types with an enumeration, a structure and a container" width="720"/></a></div>

---

### 3. Visual State Machine Designer

- Design finite state machines as `.fsml` documents: a deterministic, diff-friendly XML format
- Paint hierarchical state graphs with unlimited nesting, prioritized transitions, guards, and typed operations
- Declare the machine's data types, attributes, events, timers, and methods on dedicated pages, exactly as in the interface designer
- Continuous background validation reports errors and design smells without blocking editing

Full guide: [**State Machine Designer**](./docs/fsm-designer.md).

**Behaviour becomes a reviewable artifact instead of hand-written control flow.**

---

### 4. Multi-Instance Real-Time Log Viewer & Analyzer

- **Real-time log aggregation** from multiple processes and machines
- **Runtime filtering by scope, priority, module, and source**
- Dynamic log-level control applied *on target processes*
- Designed for debugging **concurrent and distributed execution flows**

**Logs are filtered at the source, not after the fact.**

Guide: [**Live Logging**](https://github.com/aregtech/areg-sdk/blob/master/docs/wiki/06f-lusan-live-logging.md).

---

### 5. Offline Log Viewer & Performance Analyzer

- Open and inspect saved `.sqlog` files
- Apply advanced filters and text search
- Measure execution timing and performance characteristics
- Analyze failures that cannot be reproduced live

<div align="center"><a href="./docs/images/lusan-offline-log.png"><img src="./docs/images/lusan-offline-log.png" alt="A recorded log of three processes: the scopes on the left, the log entries in the middle, and below all calls made inside the selected call with its duration of 255 µs" width="720"/></a></div>

*The log of three processes in one window. The panel below shows everything that ran inside the selected call, and how long the call took.*

Guide: [**Offline Logging**](https://github.com/aregtech/areg-sdk/blob/master/docs/wiki/06g-lusan-offline-logging.md).

---

### 6. Live Log Collector Integration

To enable live logging:

- Applications must be built with the **Areg library** with enabled logging (see example [**logging**](https://github.com/aregtech/areg-sdk/blob/master/examples/07_logging/src/main.cpp) of Areg SDK)
- A `logcollector` process of Areg SDK must be running (console or system service)
- A `lusan.init` file defines how Lusan connects to the collector
- Target processes use `areg.init` to define initial logging scopes and priorities

Once `logcollector` is available and `lusan` is connected:

- Lusan immediately receives logs from all connected processes
- Developers can dynamically change logging scopes and priorities
- Changes can be persisted back into `areg.init` for future runs

This enables **system-wide logging control without restarting applications**.

---

## Download

Ready-to-run archives for Windows, Linux and macOS are attached to every [**release**](https://github.com/aregtech/areg-sdk-tools/releases). The Linux archive uses the Qt 6 runtime of the system.
What changed in each version is in [`CHANGELOG.md`](CHANGELOG.md).

---

## Build from Sources

### Requirements

| | |
|---|---|
| **Qt** | 6.4 or newer (Widgets, LinguistTools) |
| **CMake** | 3.25 or newer |
| **Compiler** | C++17: MSVC 2022 or newer, GCC, Clang, Apple Clang |
| **Areg SDK** | 2.0.0. Fetched automatically when it is not installed |
| **Network** | the first configure fetches the Areg SDK and the Qt Advanced Docking System |

### Build with CMake

```bash
git clone https://github.com/aregtech/areg-sdk-tools.git
cd areg-sdk-tools
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<path-to-Qt>/6.x/<kit>
cmake --build build -j
```

`CMAKE_PREFIX_PATH` is needed only when Qt is not found on its own, for example `C:/Qt/6.8.1/msvc2022_64`.

### Build with Qt Creator

1. Open `CMakeLists.txt` of `areg-sdk-tools` in **Qt Creator**
2. Select a Qt 6 kit
3. Configure and build

More options and troubleshooting: [**Building Lusan**](https://github.com/aregtech/areg-sdk/blob/master/docs/wiki/06c-build-lusan.md).

### Run the tests

```bash
cmake -B build -DLUSAN_BUILD_TESTS=ON
cmake --build build -j
ctest --test-dir build -j 8             # everything
ctest --test-dir build -j 8 -L unit     # documents, models and rules only, a few seconds
```

The labels are `unit`, `ui` (widgets and windows) and `slow` (long runs).

### Run and install

| Platform | Result of the build |
|---|---|
| 🪟 **Windows** | `build/bin` is the complete application: `lusan.exe`, the Qt runtime, the Areg libraries and tools (`logcollector`, `mtrouter`), `config/`, `schema/` and `licenses/`. Run it from there or copy the folder anywhere |
| 🍎 **macOS** | `build/bin/lusan.app`, a self-contained bundle |
| 🐧 **Linux** | `build/bin/lusan`, using the system Qt. Install with `cmake --install build --prefix <dir>` (default `/usr/local`): the application, the Areg runtime, the desktop entry and the icons |

First steps after the build, the `lusan.init` file and the connection to `logcollector`: [**Setting up Lusan**](https://github.com/aregtech/areg-sdk/blob/master/docs/wiki/06d-setup-lusan.md).

---

## Included Tools

* **Service Interface Designer**
  Visual design and validation of Areg service interfaces (`.siml`)

* **Data Type Designer**
  Shared data types (`.dtml`) for interfaces and state machines

* **State Machine Designer**
  Visual design and validation of hierarchical state machines (`.fsml`)

* **Multi-Instance Real-Time Log Viewer & Analyzer**
  Live log streaming, filtering, and runtime control

* **Multi-Instance Offline Log Viewer & Analyzer**
  Load `.sqlog` files, analyze failures, and measure performance

---

## Documentation

All guides are listed in [`docs/README.md`](docs/README.md).

---

## License

The sources of Lusan are released under the **Apache version 2.0 License**. It uses sources of Areg SDK, which are released under the **Apache License 2.0**. 
You are free to use, modify, and distribute the software in accordance with the license terms.

Lusan also links Qt 6 (LGPLv3) and the Qt Advanced Docking System (LGPL-2.1) as
shared libraries; see [`licenses/THIRD-PARTY-NOTICES.md`](licenses/THIRD-PARTY-NOTICES.md)
for the full attribution and the license texts that ship alongside the binary.

---

## Call to Action

* 🐞 **Found a bug?** Open an issue.
* 💡 **Have an idea?** Start a discussion.
* 🔧 **Want to contribute?** Pick an unassigned issue and leave a short comment before starting.
* 🚀 **Building with Areg?** Use Lusan — it is the fastest way to stay in control of your system.
* 🌟 **Liked Lusan or Areg SDK project?** Star [Areg SDK](https://github.com/aregtech/areg-sdk/) and [Lusan](https://github.com/aregtech/areg-sdk-tools/) to help us to increase the community.

Contributions and feedback are welcome and highly appreciated.
