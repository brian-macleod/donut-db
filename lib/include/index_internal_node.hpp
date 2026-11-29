// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <cassert>

#include "index_key_serializer.hpp"
#include "index_node.hpp"

namespace storage {

// With n separator keys K0..K(n-1) the node has n + 1 children C0..Cn, where
// Cn is the rightmost child stored in the header:
//
//     Ci holds keys <  Ki      (for i < n)
//     Cn holds keys >= K(n-1)
template <typename T>
class IndexInternalNode : public IndexNode<T> {
public:
    // Largest key accepted so that at least four entries always fit in a
    // node. This guarantees a split can always produce two valid halves.
    static constexpr size_t MaxKeySize() {
        return ((IndexNode<T>::kPageSize - kHeaderSize) / 4)
                - IndexNode<T>::kSlotSize
                - kKeyBytesCellOffset;
    }

    // Bytes an entry with a key of key_size bytes occupies, including its slot.
    static constexpr size_t EntryBytes(size_t key_size) {
        return kKeyBytesCellOffset + key_size + IndexNode<T>::kSlotSize;
    }

    // Stamps a freshly created page as an internal node with no separator
    // keys and a single child. Call this before constructing an
    // IndexInternalNode over the page.
    static void Format(
            uint8_t* data,
            page_id_t page_id,
            page_id_t rightmost_child_id) {
        IndexNode<T>::InitializeHeader(data, IndexNodeType::Internal, page_id, kHeaderSize);

        IndexInternalNode<T> node(data);
        node.SetChildId(0, rightmost_child_id);
    }

    explicit IndexInternalNode(uint8_t* data)
            : IndexNode<T>(data, kHeaderSize) {
        assert(!this->IsLeaf());
    }

    // Returns the index of the first separator key strictly greater than key.
    // This is also the index of the child that should contain key.
    size_t FindSlot(const T& key, const KeyComparator<T>& comp) const {
        size_t left = 0;
        size_t right = this->Size();
        while (left < right) {
            size_t mid = left + (right - left) / 2;
            if (!comp(key, GetKey(mid))) {
                left = mid + 1;
            } else {
                right = mid;
            }
        }
        return left;
    }

    // Valid for index in [0, Size()]. Index Size() is the rightmost child.
    page_id_t GetChildId(size_t index) const {
        if (index == this->Size()) {
            return this->template GetValue<page_id_t>(kRightmostChildIdOffset);
        }

        uint16_t offset = this->GetCellOffset(index);
        return this->template GetValue<page_id_t>(offset + kChildIdCellOffset);
    }

    void SetChildId(size_t index, page_id_t child_id) {
        if (index == this->Size()) {
            this->SetValue(child_id, kRightmostChildIdOffset);
            return;
        }

        uint16_t offset = this->GetCellOffset(index);
        this->SetValue(child_id, offset + kChildIdCellOffset);
    }

    // Returns false, changing nothing, if the entry does not fit.
    bool Insert(size_t index, page_id_t child_id, const T& key) {
        size_t key_size = KeySerializer<T>::Size(key);
        uint16_t cell_size = static_cast<uint16_t>(kKeyBytesCellOffset + key_size);

        uint16_t offset = this->InsertCell(index, cell_size);
        if (offset == 0) {
            return false;
        }

        this->template SetValue<uint16_t>(static_cast<uint16_t>(key_size),
                                          offset + kKeyLenCellOffset);
        this->template SetValue<page_id_t>(child_id, offset + kChildIdCellOffset);
        KeySerializer<T>::Serialize(key, this->GetData() + offset + kKeyBytesCellOffset);
        return true;
    }

    // Records that the child reached via index split in two: the original
    // child page stays as left_id, right_id is its new right sibling, and key
    // separates them. Returns false, changing nothing, if it does not fit.
    bool InsertSeparator(size_t index, const T& key, page_id_t left_id, page_id_t right_id) {
        if (!Insert(index, left_id, key)) {
            return false;
        }

        // The pointer that used to reference the original child now follows
        // the new separator and must point at the right sibling.
        SetChildId(index + 1, right_id);
        return true;
    }

    T GetKey(size_t index) const override {
        uint16_t offset = this->GetCellOffset(index);
        uint16_t key_size = this->template GetValue<uint16_t>(offset + kKeyLenCellOffset);
        return KeySerializer<T>::Deserialize(
                this->GetData() + offset + kKeyBytesCellOffset, key_size);
    }

protected:
    uint16_t GetCellSize(uint16_t cell_offset) const override {
        uint16_t key_size = this->template GetValue<uint16_t>(cell_offset + kKeyLenCellOffset);
        return static_cast<uint16_t>(kKeyBytesCellOffset + key_size);
    }

private:
    // [12] page_id_t  rightmost_child_id
    static constexpr size_t kRightmostChildIdOffset =
            IndexNode<T>::kCommonHeaderSize;
    static constexpr uint16_t kHeaderSize = IndexNode<T>::kCommonHeaderSize + 4;

    // Cell Layout: key_len (16) | child_page_id (32) | key_bytes (n)
    static constexpr size_t kKeyLenCellOffset   = 0;
    static constexpr size_t kChildIdCellOffset  = kKeyLenCellOffset + sizeof(uint16_t);
    static constexpr size_t kKeyBytesCellOffset = kChildIdCellOffset + sizeof(page_id_t);
};

} // namespace storage
