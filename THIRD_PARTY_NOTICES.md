# Third-party notices

This file records third-party software that is distributed with, linked
into, modified by, or used to generate LR2021-LoRa. Keep it synchronized
with the dependency lockfile, upstream compatibility matrix and release
SBOM.

## Current repository status

As of 2026-12-10, this repository contains project planning and licensing
documents only. It does not yet vendor, link or distribute source code from
the projects listed below. They are recorded as **planned dependencies** so
their licensing requirements are addressed before integration.

When a dependency is added, replace its planned status with the exact
repository URL, tag and commit, copy all copyright and attribution notices
from that revision, and include its complete license text when required.
Do not rely on this preliminary inventory as a substitute for checking the
selected upstream revision.

## Planned dependencies

### Meshtastic firmware

- Project: Meshtastic firmware
- Source: <https://github.com/meshtastic/firmware>
- Planned use: Meshtastic protocol runtime, radio behavior and compatible
  BLE/protobuf API
- Upstream license: GNU General Public License version 3; confirm whether
  the selected revision declares `GPL-3.0-only` or `GPL-3.0-or-later`
- Status: planned, not currently included

Meshtastic is the copyleft dependency that determines the conservative
license choice for the combined firmware. Preserve upstream copyright,
license, source-availability and modification notices for every integrated
revision.

### Meshtastic protobuf definitions

- Project: Meshtastic protobufs
- Source: <https://github.com/meshtastic/protobufs>
- Planned use: Meshtastic wire and client API definitions
- Upstream license: verify the exact license and any generated-code notices
  at the pinned revision before generating or distributing code
- Status: planned, not currently included

Generated files do not automatically lose upstream notices. Record the
generator version, source commit and applicable license alongside generated
artifacts.

### MeshCore

- Project: MeshCore
- Source: <https://github.com/meshcore-dev/MeshCore>
- Planned use: MeshCore repeater protocol, routing and remote administration
- Upstream license: MIT License
- Status: planned, not currently included

When MeshCore code is incorporated, copy the exact MIT copyright and
permission notice from the pinned upstream revision into this file or an
adjacent unmodified license file, and retain it in source and binary
distributions as required.

### RadioLib

- Project: RadioLib
- Source: <https://github.com/jgromes/RadioLib>
- Planned use: LR2021 driver support and multi-SF radio operations
- Upstream license: MIT License
- Upstream copyright: Copyright (c) 2018 Jan Gromeš
- Status: planned, not currently included

When RadioLib code is incorporated, retain the following notice and verify
it against the pinned revision:

> MIT License
>
> Copyright (c) 2018 Jan Gromeš
>
> Permission is hereby granted, free of charge, to any person obtaining a
> copy of this software and associated documentation files (the "Software"),
> to deal in the Software without restriction, including without limitation
> the rights to use, copy, modify, merge, publish, distribute, sublicense,
> and/or sell copies of the Software, and to permit persons to whom the
> Software is furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in
> all copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
> IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
> FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
> AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
> LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
> FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
> DEALINGS IN THE SOFTWARE.

## Toolchains, SDKs and binary components

The framework, ESP32 toolchain, Espressif SDK, board support packages,
bootloader, partition tools, web assets and any prebuilt libraries have not
yet been selected. Before they are added or used in release artifacts:

1. pin their versions and sources;
2. record their licenses and copyright notices here;
3. distinguish build-only tools from components shipped in firmware;
4. document any source-offer, attribution or redistribution obligations;
5. include them in the release SBOM;
6. reject components whose terms conflict with GPL distribution.

Hardware datasheets, trademarks and protocol names are references, not
software dependencies. Do not copy vendor example code, binary blobs, fonts,
images or web assets without recording their provenance and license.

## Maintainer checklist

- Review this file whenever a dependency or generated artifact changes.
- Preserve notices in vendored and patched upstream files.
- Mark local modifications to GPL-covered upstream code.
- Publish corresponding source for distributed GPL-covered binaries.
- Package `LICENSE`, `NOTICE` and this file with source releases.
- Include license and source links with binary-only release downloads.
- Generate and archive an SBOM for each release.
- Treat missing or ambiguous license information as a release blocker.

This inventory documents project compliance decisions; it is not legal
advice and does not replace the license text of any upstream component.
