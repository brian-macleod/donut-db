// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <fstream>
#include <mutex>

#include "types.h"

namespace storage {

class DiskManager {
public:
    explicit DiskManager(const std::string& filename);
    ~DiskManager();

    page_id_t AllocatePage();
    size_t GetNumPages() const;
    void ReadPage(page_id_t page_id, uint8_t* page_data);
    void WritePage(page_id_t page_id, const uint8_t* page_data);

private:
    uint32_t GetPageOffset(page_id_t page_id) const;

    std::string filename_;
    page_id_t num_pages_;
    std::fstream stream_;
    std::mutex io_mutex_;
};

} // namespace storage
