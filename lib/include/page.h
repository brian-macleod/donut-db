#pragma once

#include <cstdint>

#include "page_header.h"
#include "page_slot.h"
#include "types.h"

namespace storage {

constexpr uint32_t PAGE_SIZE = 4096;

class Page {
public:
    Page();
    size_t GetFreeSpace();
    uint8_t* GetRawData();
    const uint8_t* GetRawData() const;
    uint8_t* GetTuple(uint32_t slot_id);
    int32_t InsertTuple(const uint8_t* tuple_bytes, uint32_t length);
    void Reset();

    page_id_t id_;
    size_t pin_count_;
    bool is_dirty_;

private:
    PageHeader* GetHeader();
    PageSlot* GetSlots();

    uint8_t data_[PAGE_SIZE];
};

} // namespace storage
