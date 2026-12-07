// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>

namespace storage {

    using frame_id_t = int32_t;
    using page_id_t = int32_t;
    using slot_id_t = int32_t;

    constexpr page_id_t INVALID_PAGE_ID = -1;
    constexpr uint32_t PAGE_SIZE = 4096;

} // namespace storage
