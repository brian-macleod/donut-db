// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#include "disk_manager.h"

#include <iostream>
#include <string>

#include "page.h"

namespace storage {

DiskManager::DiskManager(const std::string& filename)
        : filename_(filename), num_pages_(0) {
    stream_.open(
        filename_, std::ios::binary | std::ios::in | std::ios::out);

    // If the file doesn't exist, create it
    if (!stream_.is_open()) {
        stream_.open(
            filename_,
            std::ios::binary |
            std::ios::trunc |
            std::ios::out |
            std::ios::in);
    }

    // If the stream still isn't open, something went wrong
    if (!stream_.is_open()) {
        throw std::runtime_error(
            "Failed to create/open database file: " + filename_);
    }

    stream_.seekg(0, std::ios::end);
    std::streampos file_size = stream_.tellg();
    num_pages_ = static_cast<int32_t>(file_size / PAGE_SIZE);
}

DiskManager::~DiskManager() {
    if (stream_.is_open()) {
        stream_.close();
    }
}

page_id_t DiskManager::AllocatePage() {
    std::lock_guard<std::mutex> guard(io_mutex_);

    uint8_t empty_page[PAGE_SIZE] = { 0 };
    page_id_t new_page_id = num_pages_++;
    uint32_t offset = GetPageOffset(new_page_id);

    stream_.seekp(offset);
    stream_.write(reinterpret_cast<const char*>(empty_page), PAGE_SIZE);
    stream_.flush();

    return new_page_id;
}

size_t DiskManager::GetNumPages() const {
    return num_pages_;
}

uint32_t DiskManager::GetPageOffset(page_id_t page_id) const {
    return page_id * PAGE_SIZE;
}

void DiskManager::ReadPage(page_id_t page_id, uint8_t* page_data) {
    std::lock_guard<std::mutex> guard(io_mutex_);

    uint32_t offset = GetPageOffset(page_id);

    stream_.seekg(0, std::ios::end);
    if (offset >= static_cast<uint32_t>(stream_.tellg())) {
        std::cerr << "Attempted read out of bounds on page "
            << page_id << std::endl;
        std::memset(page_data, 0, PAGE_SIZE);
        return;
    }

    stream_.seekg(offset);
    stream_.read(reinterpret_cast<char*>(page_data), PAGE_SIZE);

    if (!stream_) {
        stream_.clear();
        throw std::runtime_error(
            "I/O error occurred while reading page " +
            std::to_string(page_id));
    }
}

void DiskManager::WritePage(page_id_t page_id, const uint8_t* page_data) {
    std::lock_guard<std::mutex> guard(io_mutex_);

    uint32_t offset = GetPageOffset(page_id);

    stream_.seekp(offset);
    stream_.write(reinterpret_cast<const char*>(page_data), PAGE_SIZE);

    if (!stream_) {
        stream_.clear();
        throw std::runtime_error(
            "I/O error occurred while writing page " +
            std::to_string(page_id));
    }

    stream_.flush();
}

} // namespace storage
