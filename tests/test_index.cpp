// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#include <gtest/gtest.h>

#include <vector>

#include "index.hpp"
#include "page.h"

TEST(IndexNode, TODO) {
    std::vector<uint8_t> data(storage::PAGE_SIZE);
    auto disk_manager = std::make_shared<storage::DiskManager>("test_file.db");
    auto bpm = std::make_shared<storage::BufferPoolManager>(10, disk_manager);
    storage::Index<std::string> index(storage::INVALID_PAGE_ID, bpm);
    index.Insert("Hello World", { 1, 2 });
    EXPECT_TRUE(true);
}