// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <cassert>

#include "index_key_serializer.hpp"
#include "index_node.hpp"
#include "record_id.h"

namespace storage {

template <typename T>
class IndexLeafNode : public IndexNode<T> {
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

    // Stamps a freshly created page as an empty leaf. Call this before
    // constructing an IndexLeafNode over the page.
    static void Format(
            uint8_t* data,
            page_id_t page_id,
            page_id_t previous_id = INVALID_PAGE_ID,
            page_id_t next_id = INVALID_PAGE_ID) {
        IndexNode<T>::InitializeHeader(data, IndexNodeType::Leaf, page_id, kHeaderSize);

        IndexLeafNode<T> node(data);
        node.SetPrevious(previous_id);
        node.SetNext(next_id);
    }

    explicit IndexLeafNode(uint8_t* data)
            : IndexNode<T>(data, kHeaderSize) {
        assert(this->IsLeaf());
    }

    // Returns the index of the first entry whose key is >= key, or Size() if
    // there is none.
    size_t FindSlot(const T& key, const KeyComparator<T>& comp) const {
        size_t left = 0;
        size_t right = this->Size();
        while (left < right) {
            size_t mid = left + (right - left) / 2;
            if (comp(GetKey(mid), key)) {
                left = mid + 1;
            } else {
                right = mid;
            }
        }
        return left;
    }

    // Whether the entry at index exists and its key equals key.
    bool KeyEquals(size_t index, const T& key, const KeyComparator<T>& comp) const {
        if (index >= this->Size()) {
            return false;
        }
        T slot_key = GetKey(index);
        return !comp(slot_key, key) && !comp(key, slot_key);
    }

    // Returns false, changing nothing, if the entry does not fit.
    bool Insert(size_t index, const T& key, RecordId record_id) {
        size_t key_size = KeySerializer<T>::Size(key);
        uint16_t cell_size = static_cast<uint16_t>(kKeyBytesCellOffset + key_size);

        uint16_t offset = this->InsertCell(index, cell_size);
        if (offset == 0) {
            return false;
        }

        this->template SetValue<uint16_t>(static_cast<uint16_t>(key_size),
                                          offset + kKeyLenCellOffset);
        this->template SetValue<page_id_t>(record_id.page_id,
                                           offset + kRidPageIdCellOffset);
        this->template SetValue<uint16_t>(record_id.slot_id,
                                          offset + kRidSlotIdCellOffset);
        KeySerializer<T>::Serialize(key, this->GetData() + offset + kKeyBytesCellOffset);
        return true;
    }

    void Remove(size_t index) {
        this->RemoveCell(index);
    }

    T GetKey(size_t index) const override {
        uint16_t offset = this->GetCellOffset(index);
        uint16_t key_size = this->template GetValue<uint16_t>(offset + kKeyLenCellOffset);
        return KeySerializer<T>::Deserialize(
                this->GetData() + offset + kKeyBytesCellOffset, key_size);
    }

    RecordId GetRecordId(size_t index) const {
        uint16_t offset = this->GetCellOffset(index);

        RecordId record_id;
        record_id.page_id = this->template GetValue<page_id_t>(offset + kRidPageIdCellOffset);
        record_id.slot_id = this->template GetValue<uint16_t>(offset + kRidSlotIdCellOffset);
        return record_id;
    }

    page_id_t Next() const {
        return this->template GetValue<page_id_t>(kNextPageIdOffset);
    }

    page_id_t Previous() const {
        return this->template GetValue<page_id_t>(kPrevPageIdOffset);
    }

    void SetNext(page_id_t page_id) {
        this->SetValue(page_id, kNextPageIdOffset);
    }

    void SetPrevious(page_id_t page_id) {
        this->SetValue(page_id, kPrevPageIdOffset);
    }

protected:
    uint16_t GetCellSize(uint16_t cell_offset) const override {
        uint16_t key_size = this->template GetValue<uint16_t>(cell_offset + kKeyLenCellOffset);
        return static_cast<uint16_t>(kKeyBytesCellOffset + key_size);
    }

private:
    // [12] page_id_t  prev_leaf_id
    // [16] page_id_t  next_leaf_id
    static constexpr size_t kPrevPageIdOffset = IndexNode<T>::kCommonHeaderSize;
    static constexpr size_t kNextPageIdOffset = kPrevPageIdOffset + 4;
    static constexpr uint16_t kHeaderSize = IndexNode<T>::kCommonHeaderSize + 8;

    // Cell Layout: key_len (16) | rid_page_id (32) | rid_slot_id (16) | key_bytes (n)
    static constexpr size_t kKeyLenCellOffset    = 0;
    static constexpr size_t kRidPageIdCellOffset = kKeyLenCellOffset + sizeof(uint16_t);
    static constexpr size_t kRidSlotIdCellOffset = kRidPageIdCellOffset + sizeof(page_id_t);
    static constexpr size_t kKeyBytesCellOffset  = kRidSlotIdCellOffset + sizeof(uint16_t);
};

} // namespace storage
