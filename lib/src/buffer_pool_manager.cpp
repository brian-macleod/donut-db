// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#include "buffer_pool_manager.h"

namespace storage {

constexpr frame_id_t INVALID_FRAME_ID = -1;

BufferPoolManager::BufferPoolManager(
        size_t pool_size,
        std::shared_ptr<DiskManager> disk_manager)
        : disk_manager_(disk_manager) {
    page_pool_.resize(pool_size);
    for (frame_id_t i = 0; i < pool_size; ++i) {
        unused_frames_.push_back(i);
    }
}

BufferPoolManager::~BufferPoolManager() {
    FlushAllPages();
}

Page* BufferPoolManager::CreatePage() {
    std::lock_guard<std::mutex> lock(pool_mutex_);

    frame_id_t frame_id = INVALID_FRAME_ID;
    if (!unused_frames_.empty()) {
        frame_id = unused_frames_.front();
        unused_frames_.pop_front();
    }
    else {
        std::optional<frame_id_t> evicted_frame = EvictPage();
        if (evicted_frame) {
            frame_id = *evicted_frame;
        }
        else {
            return nullptr;
        }
    }

    page_id_t page_id = disk_manager_->AllocatePage();
    frame_map_[page_id] = frame_id;

    Page& page = page_pool_[frame_id];
    page.id_ = page_id;
    page.pin_count_ = 1;
    page.is_dirty_ = false;

    replacer_.pin(frame_id);

    return &page;
}

std::optional<frame_id_t> BufferPoolManager::EvictPage() {
    if (replacer_.empty()) {
        return std::nullopt;
    }

    frame_id_t evicted_frame = replacer_.back();
    replacer_.pop_back();

    Page& page = page_pool_[evicted_frame];

    if (page.is_dirty_) {
        disk_manager_->WritePage(page.id_, page.GetRawData());
    }

    frame_map_.erase(page.id_);
    return evicted_frame;
}

Page* BufferPoolManager::FetchPage(page_id_t page_id) {
    std::lock_guard<std::mutex> lock(pool_mutex_);

    if (auto it = frame_map_.find(page_id); it != frame_map_.end()) {
        Page& page = page_pool_[it->second];
        page.pin_count_++;
        replacer_.pin(it->second);
        return &page;
    }

    frame_id_t frame_id = INVALID_FRAME_ID;
    if (!unused_frames_.empty()) {
        frame_id = unused_frames_.front();
        unused_frames_.pop_front();
    }
    else {
        std::optional<frame_id_t> evicted_frame = EvictPage();
        if (evicted_frame) {
            frame_id = *evicted_frame;
        }
        else {
            return nullptr;
        }
    }

    Page& page = page_pool_[frame_id];
    page.id_ = page_id;
    page.pin_count_ = 1;
    page.is_dirty_ = false;

    frame_map_[page_id] = frame_id;

    disk_manager_->ReadPage(page_id, page.GetRawData());

    return &page;
}

void BufferPoolManager::FlushAllPages() {
    for (const auto& [page_id, frame_id] : frame_map_) {
        Page& page = page_pool_[frame_id];
        if (page.is_dirty_) {
            disk_manager_->WritePage(page_id, page.GetRawData());
            page.is_dirty_ = false;
        }
    }
}

bool BufferPoolManager::FlushPage(page_id_t page_id) {
    std::lock_guard<std::mutex> lock(pool_mutex_);

    if (frame_map_.find(page_id) == frame_map_.end()) {
        return false;
    }

    frame_id_t frame_id = frame_map_[page_id];
    Page& page = page_pool_[frame_id];
    if (page.is_dirty_) {
        disk_manager_->WritePage(page_id, page.GetRawData());
        page.is_dirty_ = false;
    }

    return true;
}

void BufferPoolManager::UnpinPage(page_id_t page_id, bool is_dirty) {
    std::lock_guard<std::mutex> lock(pool_mutex_);

    if (frame_map_.find(page_id) == frame_map_.end()) {
        return;
    }

    frame_id_t frame_id = frame_map_[page_id];
    Page& page = page_pool_[frame_id];

    if (page.pin_count_ == 0) {
        return;
    }

    page.pin_count_--;
    page.is_dirty_ |= is_dirty;

    if (page.pin_count_ == 0) {
        replacer_.unpin(frame_id);
    }
}

} // namespace storage
