// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdint>

namespace dualmesh::bringup {

struct Lr2021VersionSample {
    uint16_t status = 0;
    uint8_t major = 0;
    uint8_t minor = 0;
};

struct Lr2021ProbeResult {
    const char *result = "not_run";
    Lr2021VersionSample first;
    Lr2021VersionSample second;
};

// Operate once at startup from the board diagnostic task.
Lr2021ProbeResult probeLr2021();

} // namespace dualmesh::bringup
