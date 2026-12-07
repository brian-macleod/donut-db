// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <list>
#include <unordered_map>

#include "types.h"

namespace storage {

class LruReplacer : public std::list<frame_id_t>
{
public:
    LruReplacer();
    void pin(frame_id_t id);
    void unpin(frame_id_t id);

private:
    std::unordered_map<frame_id_t, std::list<frame_id_t>::iterator> cache_map_;
};

} // namespace storage
