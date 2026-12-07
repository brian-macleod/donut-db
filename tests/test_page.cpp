// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "page.h"

std::vector<uint8_t> MakeBytes(std::initializer_list<uint8_t> values) {
    return std::vector<uint8_t>(values.begin(), values.end());
}

void CompareBytes(
        const std::vector<uint8_t>& expected,
        const uint8_t* actual) {
    if (!expected.empty()) {
        EXPECT_EQ(std::memcmp(actual, expected.data(), expected.size()), 0);
    }
}

TEST(PageTest, InsertThenRetrieveReturnsSameBytes) {
    const std::vector<uint8_t> tuple = MakeBytes({ 1, 2, 3, 4, 5 });

    storage::Page page;
    storage::slot_id_t slot_id = page.InsertTuple(tuple.data(), tuple.size());
    uint8_t* result = page.GetTuple(slot_id);

    CompareBytes(tuple, result);
}

TEST(PageTest, InsertZeroLengthByteArray) {
    storage::Page page;

    storage::slot_id_t slot_id = page.InsertTuple(nullptr, 0);
    EXPECT_EQ(slot_id, -1);

    uint8_t* result = page.GetTuple(slot_id);
    EXPECT_EQ(result, nullptr);
}

TEST(PageTest, MultipleInsertsReturnDistinctIds) {
    const std::vector<uint8_t> tuple1 = MakeBytes({ 1, 2, 3 });
    const std::vector<uint8_t> tuple2 = MakeBytes({ 4, 5, 6 });
    const std::vector<uint8_t> tuple3 = MakeBytes({ 7, 8, 9 });

    storage::Page page;
    storage::slot_id_t slot1_id = page.InsertTuple(tuple1.data(), tuple1.size());
    storage::slot_id_t slot2_id = page.InsertTuple(tuple2.data(), tuple2.size());
    storage::slot_id_t slot3_id = page.InsertTuple(tuple3.data(), tuple3.size());

    EXPECT_NE(slot1_id, slot2_id);
    EXPECT_NE(slot1_id, slot3_id);
    EXPECT_NE(slot2_id, slot3_id);

    uint8_t* result1 = page.GetTuple(slot1_id);
    uint8_t* result2 = page.GetTuple(slot2_id);
    uint8_t* result3 = page.GetTuple(slot3_id);

    CompareBytes(tuple1, result1);
    CompareBytes(tuple2, result2);
    CompareBytes(tuple3, result3);
}
