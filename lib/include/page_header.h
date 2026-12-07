// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>

namespace storage {

struct PageHeader {
    uint64_t lsn;
    uint32_t data_start_offset;
    uint32_t num_slots;
};

} // namespace storage