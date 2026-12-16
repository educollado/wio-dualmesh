// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdio>
#include <cstdlib>

inline void check(bool passed, const char *expression, const char *file, int line)
{
    if (!passed) {
        std::fprintf(stderr, "%s:%d: %s failed\n", file, line, expression);
        std::exit(EXIT_FAILURE);
    }
}

#define CHECK(condition) check(condition, #condition, __FILE__, __LINE__)
