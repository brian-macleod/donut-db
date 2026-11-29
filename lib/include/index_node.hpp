// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>

#include "types.h"

namespace storage {

enum class IndexNodeType : uint8_t {
    Invalid  = 0,
    Internal = 1,
    Leaf     = 2
};

template <typename T>
using KeyComparator = std::function<bool(const T&, const T&)>;

// Slotted page layout shared by both node types:
//
//   | header | slot array -> |      free space      | <- cells |
//
// The slot array holds uint16_t cell offsets kept in key order. Cells are
// written from the end of the page toward the front, in any physical order.
// Removing a cell leaves a hole that is reclaimed the next time an insert
// needs the space.
template <typename T>
class IndexNode {
public:
    static IndexNodeType GetNodeType(uint8_t* data) {
        return GetValue<IndexNodeType>(data, kNodeTypeOffset);
    }

    IndexNodeType GetNodeType() const {
        return GetValue<IndexNodeType>(kNodeTypeOffset);
    }

    bool IsLeaf() const {
        return GetNodeType() == IndexNodeType::Leaf;
    }

    page_id_t GetPageId() const {
        return GetValue<page_id_t>(kPageIdOffset);
    }

    size_t Size() const {
        return GetValue<uint16_t>(kNumSlotsOffset);
    }

    // Removes every cell. The header (type, page id, sibling links) is kept.
    void Clear() {
        SetSize(0);
        SetCellStart(static_cast<uint16_t>(kPageSize));
        SetNumFragmentedBytes(0);
    }

protected:
    static constexpr uint16_t kCommonHeaderSize = 12;
    static constexpr size_t kSlotSize = sizeof(uint16_t);
    static constexpr size_t kPageSize = PAGE_SIZE;

    static_assert(kPageSize <= 32768, "Cell offsets are stored as uint16_t");

    explicit IndexNode(
            uint8_t* data,
            uint16_t header_size)
            : data_(data),
              header_size_(header_size) {}

    virtual ~IndexNode() = default;

    // Zeroes the header and stamps the node type and page id. Call this on a
    // freshly created page before constructing a node over it.
    static void InitializeHeader(
            uint8_t* data,
            IndexNodeType type,
            page_id_t page_id,
            uint16_t header_size) {
        std::memset(data, 0, header_size);
        SetValue<IndexNodeType>(data, type, kNodeTypeOffset);
        SetValue<uint16_t>(data, static_cast<uint16_t>(kPageSize), kCellStartOffset);
        SetValue<page_id_t>(data, page_id, kPageIdOffset);
    }

    uint16_t GetCellOffset(size_t index) const {
        size_t offset = header_size_ + (index * kSlotSize);
        return GetValue<uint16_t>(offset);
    }

    // Size in bytes of the cell that starts at the given page offset.
    virtual uint16_t GetCellSize(uint16_t cell_offset) const = 0;

    virtual T GetKey(size_t index) const = 0;

    // Reserves a cell of cell_size bytes and a slot for it at index. Returns
    // the cell's page offset, or 0 (changing nothing) if it does not fit.
    uint16_t InsertCell(size_t index, uint16_t cell_size) {
        size_t required = cell_size + kSlotSize;
        if (GetFreeSpace() < required) {
            return 0;
        }
        if (GetContiguousFreeSpace() < required) {
            Compact();
        }

        uint16_t cell_start = static_cast<uint16_t>(GetCellStart() - cell_size);
        SetCellStart(cell_start);

        size_t size = Size();
        uint8_t* slots = data_ + header_size_;
        std::memmove(slots + ((index + 1) * kSlotSize),
                     slots + (index * kSlotSize),
                     (size - index) * kSlotSize);
        SetSize(size + 1);
        SetValue<uint16_t>(cell_start, header_size_ + (index * kSlotSize));
        return cell_start;
    }

    void RemoveCell(size_t index) {
        uint16_t cell_offset = GetCellOffset(index);
        uint16_t cell_size = GetCellSize(cell_offset);

        size_t size = Size();
        uint8_t* slots = data_ + header_size_;
        std::memmove(slots + (index * kSlotSize),
                     slots + ((index + 1) * kSlotSize),
                     (size - index - 1) * kSlotSize);
        SetSize(size - 1);

        if (size == 1) {
            Clear();
        } else if (cell_offset == GetCellStart()) {
            SetCellStart(static_cast<uint16_t>(cell_offset + cell_size));
        } else {
            SetNumFragmentedBytes(
                    static_cast<uint16_t>(GetNumFragmentedBytes() + cell_size));
        }
    }

    const uint8_t* GetData() const {
        return data_;
    }

    uint8_t* GetData() {
        return data_;
    }

    template <typename V>
    static V GetValue(const uint8_t* data, size_t offset) {
        V value;
        std::memcpy(&value, data + offset, sizeof(V));
        return value;
    }

    template <typename V>
    V GetValue(size_t offset) const {
        return IndexNode::GetValue<V>(data_, offset);
    }

    template <typename V>
    static void SetValue(uint8_t* data, const V& value, size_t offset) {
        std::memcpy(data + offset, &value, sizeof(V));
    }

    template <typename V>
    void SetValue(const V& value, size_t offset) {
        IndexNode::SetValue<V>(data_, value, offset);
    }

private:
    // [0] uint8_t    node_type
    // [1] uint8_t    reserved
    // [2] uint16_t   size
    // [4] uint16_t   cell_start
    // [6] uint16_t   num_fragmented_bytes
    // [8] page_id_t  page_id
    static constexpr size_t kNodeTypeOffset     = 0;
    static constexpr size_t kNumSlotsOffset     = kNodeTypeOffset + 2;
    static constexpr size_t kCellStartOffset    = kNumSlotsOffset + 2;
    static constexpr size_t kNumFragBytesOffset = kCellStartOffset + 2;
    static constexpr size_t kPageIdOffset       = kNumFragBytesOffset + 2;

    void SetSize(size_t size) {
        SetValue<uint16_t>(static_cast<uint16_t>(size), kNumSlotsOffset);
    }

    uint16_t GetCellStart() const {
        return GetValue<uint16_t>(kCellStartOffset);
    }

    void SetCellStart(uint16_t cell_start) {
        SetValue<uint16_t>(cell_start, kCellStartOffset);
    }

    uint16_t GetNumFragmentedBytes() const {
        return GetValue<uint16_t>(kNumFragBytesOffset);
    }

    void SetNumFragmentedBytes(uint16_t num_bytes) {
        SetValue<uint16_t>(num_bytes, kNumFragBytesOffset);
    }

    // Gap between the slot array and the first cell.
    size_t GetContiguousFreeSpace() const {
        return GetCellStart() - (header_size_ + (Size() * kSlotSize));
    }

    // Gap plus the holes left behind by removed cells.
    size_t GetFreeSpace() const {
        return GetContiguousFreeSpace() + GetNumFragmentedBytes();
    }

    // Slides every live cell to the end of the page, eliminating holes.
    void Compact() {
        size_t size = Size();
        std::vector<uint8_t> scratch(kPageSize);

        size_t end = kPageSize;
        for (size_t i = 0; i < size; i++) {
            uint16_t cell_offset = GetCellOffset(i);
            uint16_t cell_size = GetCellSize(cell_offset);
            end -= cell_size;
            std::memcpy(scratch.data() + end, data_ + cell_offset, cell_size);
            SetValue<uint16_t>(static_cast<uint16_t>(end),
                               header_size_ + (i * kSlotSize));
        }

        std::memcpy(data_ + end, scratch.data() + end, kPageSize - end);
        SetCellStart(static_cast<uint16_t>(end));
        SetNumFragmentedBytes(0);
    }

    uint8_t* data_;
    uint16_t header_size_;
};

} // namespace storage
