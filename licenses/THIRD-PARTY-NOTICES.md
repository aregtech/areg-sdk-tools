# Third-Party Notices

Lusan is delivered with the components below. Each one stays under its own license, and nothing
in the license of Lusan limits the rights these licenses give you.

| Component | License | Text in this folder |
|---|---|---|
| Qt 6 | LGPL-3.0 | `Qt-LGPLv3.txt`, `GPL-3.0.txt` |
| Code of others inside Qt | different ones | `Qt-THIRD-PARTY-NOTICES.txt` |
| Qt Advanced Docking System | LGPL-2.1 | `Qt-Advanced-Docking-System-LGPL-2.1.txt` |
| ICU, in Linux packages only | Unicode license and others | `ICU-LICENSE.txt` |
| Areg SDK | Apache-2.0 | `LICENSE` |
| SQLite | public domain | none needed |
| Microsoft Visual C++ runtime and Direct3D compiler, in Windows packages only | Microsoft Software License Terms | none, see below |

## Areg SDK

- Project: https://github.com/aregtech/areg-sdk
- The `areg`, `aregextend`, `areglogger` and `aregsqlite3` libraries, and the `mtrouter` and
  `logcollector` programs where they are delivered.
- License: Apache License 2.0, the same text as the `LICENSE` file of Lusan.

## Qt 6

- Project: https://www.qt.io
- Copyright (C) The Qt Company Ltd. and other contributors.
- License: GNU Lesser General Public License version 3 (`Qt-LGPLv3.txt`). It adds permissions to the
  GNU General Public License version 3 (`GPL-3.0.txt`).
- Parts: Qt Core, Qt Gui, Qt Widgets, Qt Network, Qt SVG, and on Linux Qt D-Bus, Qt OpenGL and the
  Qt Wayland client, with their plugins.
- Use: unmodified shared libraries. Lusan is linked with them dynamically.
- **Source code:** https://download.qt.io/archive/qt/, folder of the version, `single` or
  `submodules`. **Help -> About Lusan** shows the version and links to its source code.

Qt and the Qt logo are trademarks of The Qt Company Ltd. Lusan is not a product of The Qt Company.

## Qt Advanced Docking System 5.0.0

- Project: https://github.com/githubuser0xFFFF/Qt-Advanced-Docking-System
- Copyright (C) 2017 Uwe Kindler
- License: GNU Lesser General Public License version 2.1 or later
  (`Qt-Advanced-Docking-System-LGPL-2.1.txt`).
- Use: an unmodified shared library. Lusan is linked with it dynamically.
- **Source code:** `Qt-Advanced-Docking-System-source.tar.gz` in this folder.

## Your rights to Qt and the docking library

You may change these libraries and use your own version with Lusan, and you may reverse engineer
Lusan to debug such a change:

1. Build the library from its source code, with the same major version and for the same compiler.
2. Replace the file of the library in the folder of Lusan: beside the program on Windows, in `lib`
   on Linux, in `Contents/Frameworks` of the application on macOS.
3. On macOS sign the application again: `codesign --force --deep --sign - <application>`.

Lusan does not check these files and starts with your version.

## ICU

- Project: https://icu.unicode.org
- Copyright (C) 1991-2023 Unicode, Inc. and others.
- Delivered in Linux packages only, because the Linux version of Qt uses it.

## SQLite

- Project: https://www.sqlite.org
- The authors have placed the code in the public domain.

## Microsoft libraries

Windows packages can contain the Visual C++ runtime (`msvcp140*.dll`, `vcruntime140*.dll`,
`concrt140.dll`, `vccorlib140.dll`) and `d3dcompiler_47.dll`. Copyright (C) Microsoft Corporation. They
are delivered unmodified, under the Microsoft Software License Terms.

## If you pass Lusan on

Keep this folder with every copy, complete and unchanged.
