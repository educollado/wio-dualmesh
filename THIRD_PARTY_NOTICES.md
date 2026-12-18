# Third-party notices

This file records third-party software that is distributed with, linked
into, modified by, or used to generate LR2021-LoRa. Keep it synchronized
with the dependency lockfile, upstream compatibility matrix and release
SBOM.

## Current repository status

The USB diagnostics image uses the Espressif Arduino framework and SDK
listed below. The direct link probe builds experimental binaries from the
following separately checked-out protocol sources. The stable firmware base
remains to be selected. Reference builds are tracked in the
[upstream compatibility record](docs/upstream-compatibility.md).

## Direct link probe inputs

- Meshtastic firmware `65961e2cd524f1746e855357c1991a9d3f639892` and its
  protobuf gitlink `ae43c7cec224edf58fda36c9611ff4781d59041a` carry GPLv3
  license texts. The probe builds the original sources using the Meshtastic
  Heltec V3 configuration. [Firmware source](https://github.com/meshtastic/firmware/tree/65961e2cd524f1746e855357c1991a9d3f639892)
  · [Protobuf source](https://github.com/meshtastic/protobufs/tree/ae43c7cec224edf58fda36c9611ff4781d59041a).
- MeshCore `a2921870ce519bc05db29e1a8aa6d717ba19624c` supplies the MIT-licensed
  MeshCore protocol sources and the Orson Peters Ed25519 implementation with
  its separate permissive notice. [MeshCore license](https://github.com/meshcore-dev/MeshCore/blob/a2921870ce519bc05db29e1a8aa6d717ba19624c/license.txt)
  · [Ed25519 license](https://github.com/meshcore-dev/MeshCore/blob/a2921870ce519bc05db29e1a8aa6d717ba19624c/lib/ed25519/license.txt).
- The MeshCore advert verifier also uses rweather/Crypto 0.4.0 for Ed25519
  verification. Its MIT-licensed source is pinned in the host workflow to
  `61e84b220fc8dfe83c2e04716d0fa88cfaddadf6`. Copyright © 2015 Southern Storm
  Software, Pty Ltd. for the Ed25519 implementation. [Crypto source and notice](https://github.com/rweather/arduinolibs/blob/61e84b220fc8dfe83c2e04716d0fa88cfaddadf6/libraries/Crypto/Ed25519.cpp).
- The probe uses Meshtastic's RadioLib pin
  `5878f990bdb4c95c75494a21562c0c5a49659c6f` and its Crypto pin
  `9ceb213b3967246ade4394a8ba8895dddffb4366`. The Arduino dependencies compile
  from the pinned Meshtastic build configuration. [RadioLib source](https://github.com/jgromes/RadioLib/tree/5878f990bdb4c95c75494a21562c0c5a49659c6f)
  · [Crypto source](https://github.com/meshtastic/Crypto/tree/9ceb213b3967246ade4394a8ba8895dddffb4366).

When a dependency is added, replace its planned status with the exact
repository URL, tag and commit, copy all copyright and attribution notices
from that revision, and include its complete license text when required.
Do not rely on this preliminary inventory as a substitute for checking the
selected upstream revision.

## Protocol and radio dependencies

### Meshtastic firmware

- Project: Meshtastic firmware
- Source: <https://github.com/meshtastic/firmware>
- Planned use: Meshtastic protocol runtime, radio behavior and compatible
  BLE/protobuf API
- Upstream license: GNU General Public License version 3; confirm whether
  the selected revision declares `GPL-3.0-only` or `GPL-3.0-or-later`
- Status: used in the direct link probe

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
- Status: the probe uses Meshtastic's checked-in generated files

Generated files do not automatically lose upstream notices. Record the
generator version, source commit and applicable license alongside generated
artifacts.

### MeshCore

- Project: MeshCore
- Source: <https://github.com/meshcore-dev/MeshCore>
- Planned use: MeshCore repeater protocol, routing and remote administration
- Upstream license: MIT License
- Status: portable core used in the direct link probe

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
- Status: inherited from Meshtastic in the direct link probe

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

The bench image uses these inputs:

| Component | Version and source | License and use |
| --- | --- | --- |
| pioarduino platform | [55.03.312-1](https://github.com/pioarduino/platform-espressif32/tree/2959e98a2750832bca32fd2f849c0c274a4cdd63), commit `2959e98a2750832bca32fd2f849c0c274a4cdd63` | Apache-2.0 build integration |
| Arduino-ESP32 | [3.3.12](https://github.com/espressif/arduino-esp32/tree/94afccf35fb1e401facddbcf9e13bcf7c76a31d8), commit `94afccf35fb1e401facddbcf9e13bcf7c76a31d8` | LGPL-2.1-or-later framework package |
| ESP-IDF SDK libraries | [5.5.5](https://github.com/espressif/esp-idf), SDK package `5.5.5+sha.b774170ff46` | ESP-IDF uses Apache-2.0 by default. Per-component SDK and binary notices require review before distribution |
| Espressif Xtensa GCC | [14.2.0+20260121](https://github.com/espressif/crosstool-NG) | GPL-2.0-or-later toolchain package. Linked runtime notices require review before distribution |

Before a component is used in release artifacts:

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
