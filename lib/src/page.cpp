// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#include "page.h"

#include <cstring>

#include "page_slot.h"

namespace storage {

Page::Page() {
    Reset();
}

size_t Page::GetFreeSpace() {
    PageHeader* header = GetHeader();
    int32_t slot_dir_end =
        sizeof(PageHeader) + (header->num_slots * sizeof(PageSlot));
    return header->data_start_offset - slot_dir_end;
}

PageHeader* Page::GetHeader() {
    return reinterpret_cast<PageHeader*>(data_);
}

uint8_t* Page::GetRawData() {
    return data_;
}

const uint8_t* Page::GetRawData() const {
    return data_;
}

PageSlot* Page::GetSlots() {
    return reinterpret_cast<PageSlot*>(data_ + sizeof(PageHeader));
}

uint8_t* Page::GetTuple(slot_id_t slot_id) {
    PageHeader* header = GetHeader();
    if (!header || slot_id >= header->num_slots) {
        return nullptr;
    }

    PageSlot* slots = GetSlots();
    if (!slots || slots[slot_id].length == 0) {
        return nullptr;
    }

    return data_ + slots[slot_id].offset;
}

slot_id_t Page::InsertTuple(const uint8_t* tuple_bytes, uint32_t length) {
    if (length == 0) {
        return -1; // TODO: Replace with a constant
    }

    PageHeader* header = GetHeader();

    // Determine the amount of space that's needed for the new slot
    int32_t space_needed = sizeof(PageSlot) + length;
    int32_t slot_dir_end =
        sizeof(PageHeader) + (header->num_slots * sizeof(PageSlot));

    // Check that the page has enough space for the new tuple
    if (header->data_start_offset < slot_dir_end ||
        (header->data_start_offset - slot_dir_end) < space_needed) {
            return -1; // TODO: Split the page
    }

    header->data_start_offset -= length;

    // Copy the tuple into the page
    std::memcpy(data_ + header->data_start_offset, tuple_bytes, length);

    // Add a new entry to the slot directory
    slot_id_t new_slot_id = static_cast<slot_id_t>(header->num_slots);
    
    PageSlot* slots = GetSlots();
    slots[new_slot_id].offset = header->data_start_offset;
    slots[new_slot_id].length = length;

    header->num_slots++;

    return new_slot_id;
}

void Page::Reset() {
    std::memset(data_, 0, PAGE_SIZE);

    PageHeader* header = GetHeader();
    header->lsn = 0;
    header->num_slots = 0;
    header->data_start_offset = PAGE_SIZE - 1; // TODO: Verify this
}

} // namespace Storage
