// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#include <gtest/gtest.h>

#include <concepts>
#include <vector>

#include "index_leaf_node.hpp"
#include "page.h" 

struct HeaderArgs {
    uint16_t size                   = 0;
    uint16_t cell_start             = 0;
    uint16_t num_fragmented_bytes   = 0;
    storage::page_id_t page_id      = storage::INVALID_PAGE_ID;
    storage::page_id_t prev_page_id = storage::INVALID_PAGE_ID;
    storage::page_id_t next_page_id = storage::INVALID_PAGE_ID;
};

template <typename T>
concept ByteSerializable =
        std::same_as<T, storage::page_id_t> ||
        std::same_as<T, uint8_t> ||
        std::same_as<T, uint16_t> ||
        std::same_as<T, uint32_t>;

template <ByteSerializable T>
void Append(std::vector<uint8_t>& out, T value) {
    for (size_t i = 0; i < sizeof(T); ++i) {
        uint8_t byte = static_cast<std::uint8_t>(value >> (8 * i));
        out.push_back(byte);
    }
}

std::vector<uint8_t> MakeBytes(HeaderArgs args = {}) {
    std::vector<uint8_t> buffer;

    Append(buffer, static_cast<uint16_t>(storage::IndexNodeType::Leaf));
    Append(buffer, args.size);
    Append(buffer, args.cell_start);
    Append(buffer, args.num_fragmented_bytes);
    Append(buffer, args.page_id);
    Append(buffer, args.prev_page_id);
    Append(buffer, args.next_page_id);

    buffer.resize(storage::PAGE_SIZE);
    return buffer;
}

TEST(IndexLeafNodeTest, GetNodeType) {
    std::vector<uint8_t> buffer = MakeBytes();
    storage::IndexLeafNode<std::string> node(buffer.data());
    EXPECT_EQ(node.GetNodeType(), storage::IndexNodeType::Leaf);
}

TEST(IndexLeafNodeTest, IsLeaf) {
    std::vector<uint8_t> buffer = MakeBytes();
    storage::IndexLeafNode<std::string> node(buffer.data());
    EXPECT_TRUE(node.IsLeaf());
}

TEST(IndexLeafNodeTest, Size) {
    const HeaderArgs args = { .size = 10 };
    std::vector<uint8_t> buffer = MakeBytes(args);
    storage::IndexLeafNode<std::string> node(buffer.data());
    EXPECT_EQ(node.Size(), args.size);
}

TEST(IndexLeafNodeTest, GetPageId) {
    const HeaderArgs args = { .page_id = 123 };
    std::vector<uint8_t> buffer = MakeBytes(args);
    storage::IndexLeafNode<int> node(buffer.data());
    EXPECT_EQ(node.GetPageId(), args.page_id);
}

TEST(IndexLeafNodeTest, Next) {
    const HeaderArgs args = { .next_page_id = 123 };
    std::vector<uint8_t> buffer = MakeBytes(args);
    storage::IndexLeafNode<int> node(buffer.data());
    EXPECT_EQ(node.Next(), args.next_page_id);
}

TEST(IndexLeafNodeTest, Previous) {
    const HeaderArgs args = { .prev_page_id = 456 };
    std::vector<uint8_t> buffer = MakeBytes(args);
    storage::IndexLeafNode<int> node(buffer.data());
    EXPECT_EQ(node.Previous(), args.prev_page_id);
}
