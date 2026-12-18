# SPDX-License-Identifier: GPL-3.0-or-later

import os

Import("projenv")  # Provided by PlatformIO's SCons runner.

epoch = os.environ.get("SOURCE_DATE_EPOCH", "")
if not epoch.isascii() or not epoch.isdecimal():
    raise RuntimeError("Run scripts/build-link-probe to set SOURCE_DATE_EPOCH from the pinned source.")

# Meshtastic appends its local-midnight epoch to the project compiler flags.
flags = list(projenv["CCFLAGS"])
epoch_flags = [index for index, flag in enumerate(flags) if str(flag).startswith("-DBUILD_EPOCH=")]
if len(epoch_flags) != 1:
    raise RuntimeError("Expected exactly one Meshtastic BUILD_EPOCH compiler flag.")
flags[epoch_flags[0]] = f"-DBUILD_EPOCH={epoch}"
projenv.Replace(CCFLAGS=flags)
print(f"DualMesh source epoch: {epoch}")
