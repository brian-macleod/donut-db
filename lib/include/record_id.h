// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include "types.h"

namespace storage {

struct RecordId {
    page_id_t page_id = INVALID_PAGE_ID;;
    uint32_t slot_id = 0;
};

} // namespace storage
