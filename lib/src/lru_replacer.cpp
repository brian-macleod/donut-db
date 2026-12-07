// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#include "lru_replacer.h"

namespace storage {

LruReplacer::LruReplacer() {}

void LruReplacer::pin(frame_id_t id) {
    auto it = cache_map_.find(id);
    if (it != cache_map_.end()) {
        this->erase(it->second);
        cache_map_.erase(id);
    }
}

void LruReplacer::unpin(frame_id_t id) {
    auto it = cache_map_.find(id);
    if (it == cache_map_.end()) {
        this->push_front(id);
    }
    else {
        this->splice(this->begin(), *this, it->second);
    }
    cache_map_[id] = this->begin();
}

} // namespace storage
