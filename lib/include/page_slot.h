// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>

namespace storage {

struct PageSlot {
    uint32_t offset;
    uint32_t length;
};

}; // namespace storage