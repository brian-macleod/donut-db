// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include "disk_manager.h"
#include "lru_replacer.h"
#include "page.h"
#include "types.h"

namespace storage {

class BufferPoolManager
{
public:
    BufferPoolManager(size_t pool_size, std::shared_ptr<DiskManager> disk_manager);
    ~BufferPoolManager();
    Page* CreatePage();
    Page* FetchPage(page_id_t page_id);
    void FlushAllPages();
    bool FlushPage(page_id_t page_id);
    void UnpinPage(page_id_t page_id, bool is_dirty);

private:
    std::optional<frame_id_t> EvictPage();

    std::shared_ptr<DiskManager> disk_manager_;
    std::mutex pool_mutex_;
    std::vector<Page> page_pool_;
    std::unordered_map<page_id_t, frame_id_t> frame_map_;
    std::list<frame_id_t> unused_frames_;
    LruReplacer replacer_;
};

}
