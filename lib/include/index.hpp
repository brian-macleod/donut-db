// SPDX-FileCopyrightText: 2026 Brian MacLeod
// SPDX-License-Identifier: MIT

#pragma once

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "buffer_pool_manager.h"
#include "index_leaf_node.hpp"
#include "index_internal_node.hpp"
#include "record_id.h"

namespace storage {

template <typename T>
class Index {
public:
    // Forward iterator over leaf entries in key order. Keeps one leaf pinned
    // while it is valid, so release it (let it go out of scope) when done.
    class Iterator { // TODO: Move this to a separate file
    public:
        Iterator() = default;

        Iterator(
                std::shared_ptr<BufferPoolManager> bpm,
                page_id_t page_id,
                size_t index)
                : bpm_(std::move(bpm)),
                  page_id_(page_id),
                  index_(index) {
            page_ = bpm_->FetchPage(page_id_);
            SkipExhaustedLeaves();
        }

        Iterator(const Iterator&) = delete;
        Iterator& operator=(const Iterator&) = delete;

        Iterator(Iterator&& other) noexcept
                : bpm_(std::move(other.bpm_)),
                  page_(other.page_),
                  page_id_(other.page_id_),
                  index_(other.index_) {
            other.page_ = nullptr;
        }

        Iterator& operator=(Iterator&& other) noexcept {
            if (this != &other) {
                Release();
                bpm_ = std::move(other.bpm_);
                page_ = other.page_;
                page_id_ = other.page_id_;
                index_ = other.index_;
                other.page_ = nullptr;
            }
            return *this;
        }

        ~Iterator() {
            Release();
        }

        bool IsValid() const {
            return page_ != nullptr;
        }

        T Key() const {
            IndexLeafNode<T> node(page_->GetRawData());
            return node.GetKey(index_);
        }

        RecordId Value() const {
            IndexLeafNode<T> node(page_->GetRawData());
            return node.GetRecordId(index_);
        }

        void Next() {
            index_++;
            SkipExhaustedLeaves();
        }

    private:
        // Moves forward across leaf boundaries, including past leaves that
        // Remove() emptied, until positioned on an entry or past the end.
        void SkipExhaustedLeaves() {
            while (page_ != nullptr) {
                IndexLeafNode<T> node(page_->GetRawData());
                if (index_ < node.Size()) {
                    return;
                }

                page_id_t next_id = node.Next();
                Release();
                if (next_id == INVALID_PAGE_ID) {
                    return;
                }

                page_id_ = next_id;
                page_ = bpm_->FetchPage(page_id_);
                index_ = 0;
            }
        }

        void Release() {
            if (page_ != nullptr) {
                bpm_->UnpinPage(page_id_, false);
                page_ = nullptr;
            }
        }

        std::shared_ptr<BufferPoolManager> bpm_;
        Page* page_ = nullptr;
        page_id_t page_id_ = INVALID_PAGE_ID;
        size_t index_ = 0;
    };

    Index(
            page_id_t root_page_id,
            std::shared_ptr<BufferPoolManager> bpm,
            KeyComparator<T> comp = std::less<T>{})
            : root_page_id_(root_page_id),
              bpm_(std::move(bpm)),
              comp_(std::move(comp)) {}

    // The root changes when it splits, so persist this (e.g. in the catalog)
    // after inserts and pass it back to the constructor to reopen the index.
    page_id_t RootPageId() const {
        return root_page_id_;
    }

    // Largest key, in serialized bytes, that Insert() accepts.
    static constexpr size_t MaxKeySize() {
        return std::min(IndexLeafNode<T>::MaxKeySize(),
                        IndexInternalNode<T>::MaxKeySize());
    }

    // Returns false, changing nothing, if the key already exists. Throws
    // std::invalid_argument if the key is larger than MaxKeySize().
    bool Insert(T key, RecordId record_id) {
        if (KeySerializer<T>::Size(key) > MaxKeySize()) {
            throw std::invalid_argument("Index key is too large");
        }

        if (root_page_id_ == INVALID_PAGE_ID) {
            CreateRoot(key, record_id);
            return true;
        }

        std::vector<page_id_t> path = FindLeaf(key);
        page_id_t leaf_id = path.back();
        path.pop_back();

        Page* leaf_page = bpm_->FetchPage(leaf_id);
        IndexLeafNode<T> leaf(leaf_page->GetRawData());

        size_t index = leaf.FindSlot(key, comp_);
        if (leaf.KeyEquals(index, key, comp_)) {
            bpm_->UnpinPage(leaf_id, false);
            return false;
        }

        if (leaf.Insert(index, key, record_id)) {
            bpm_->UnpinPage(leaf_id, true);
            return true;
        }
        bpm_->UnpinPage(leaf_id, false);

        Separator separator = SplitLeaf(leaf_id, key, record_id);
        InsertIntoParents(key, path, std::move(separator));
        return true;
    }

    std::optional<RecordId> Find(const T& key) {
        if (root_page_id_ == INVALID_PAGE_ID) {
            return std::nullopt;
        }

        page_id_t leaf_id = FindLeaf(key).back();
        Page* leaf_page = bpm_->FetchPage(leaf_id);
        IndexLeafNode<T> leaf(leaf_page->GetRawData());

        std::optional<RecordId> result;
        size_t index = leaf.FindSlot(key, comp_);
        if (leaf.KeyEquals(index, key, comp_)) {
            result = leaf.GetRecordId(index);
        }

        bpm_->UnpinPage(leaf_id, false);
        return result;
    }

    // Deletes the entry from its leaf. Returns false if the key is not
    // present.
    //
    // Underfull nodes are not merged or redistributed. Separator keys stay
    // valid, lookups and scans remain correct, and space freed inside a page is
    // reused by later inserts, but the tree never shrinks and no page is ever
    // returned to the buffer pool.
    bool Remove(const T& key) {
        if (root_page_id_ == INVALID_PAGE_ID) {
            return false;
        }

        page_id_t leaf_id = FindLeaf(key).back();
        Page* leaf_page = bpm_->FetchPage(leaf_id);
        IndexLeafNode<T> leaf(leaf_page->GetRawData());

        size_t index = leaf.FindSlot(key, comp_);
        if (!leaf.KeyEquals(index, key, comp_)) {
            bpm_->UnpinPage(leaf_id, false);
            return false;
        }

        leaf.Remove(index);
        bpm_->UnpinPage(leaf_id, true);
        return true;
    }

    // Iterator positioned at the smallest key.
    Iterator Begin() {
        if (root_page_id_ == INVALID_PAGE_ID) {
            return Iterator();
        }

        page_id_t curr_page_id = root_page_id_;
        while (true) {
            Page* page = bpm_->FetchPage(curr_page_id);
            if (IndexNode<T>::GetNodeType(page->GetRawData()) == IndexNodeType::Leaf) {
                bpm_->UnpinPage(curr_page_id, false);
                return Iterator(bpm_, curr_page_id, 0);
            }

            IndexInternalNode<T> node(page->GetRawData());
            page_id_t child_id = node.GetChildId(0);
            bpm_->UnpinPage(curr_page_id, false);
            curr_page_id = child_id;
        }
    }

    // Iterator positioned at the first entry whose key is >= key.
    Iterator LowerBound(const T& key) {
        if (root_page_id_ == INVALID_PAGE_ID) {
            return Iterator();
        }

        page_id_t leaf_id = FindLeaf(key).back();
        Page* leaf_page = bpm_->FetchPage(leaf_id);
        IndexLeafNode<T> leaf(leaf_page->GetRawData());
        size_t index = leaf.FindSlot(key, comp_);
        bpm_->UnpinPage(leaf_id, false);

        return Iterator(bpm_, leaf_id, index);
    }

private:
    // A completed split: key separates left (keys < key) from right.
    struct Separator {
        T key;
        page_id_t left_id;
        page_id_t right_id;
    };

    struct LeafEntry {
        T key;
        RecordId record_id;
    };

    struct InternalEntry {
        page_id_t child_id;
        T key;
    };

    void CreateRoot(const T& key, RecordId record_id) {
        Page* root_page = bpm_->CreatePage();
        root_page_id_ = root_page->id_;

        IndexLeafNode<T>::Format(root_page->GetRawData(), root_page_id_);
        IndexLeafNode<T> node(root_page->GetRawData());
        node.Insert(0, key, record_id);
        bpm_->UnpinPage(root_page_id_, true);
    }

    // Called when the root itself split: the tree grows one level taller.
    void CreateInternalRoot(const Separator& separator) {
        Page* root_page = bpm_->CreatePage();
        root_page_id_ = root_page->id_;

        IndexInternalNode<T>::Format(
                root_page->GetRawData(), root_page_id_, separator.right_id);
        IndexInternalNode<T> node(root_page->GetRawData());
        node.Insert(0, separator.left_id, separator.key);
        bpm_->UnpinPage(root_page_id_, true);
    }

    // Returns the page ids from the root down to the leaf that should hold key.
    std::vector<page_id_t> FindLeaf(const T& key) {
        std::vector<page_id_t> path;
        page_id_t curr_page_id = root_page_id_;
        while (curr_page_id != INVALID_PAGE_ID) {
            path.push_back(curr_page_id);

            Page* page = bpm_->FetchPage(curr_page_id);
            IndexNodeType type = IndexNode<T>::GetNodeType(page->GetRawData());

            if (type == IndexNodeType::Leaf) {
                bpm_->UnpinPage(curr_page_id, false);
                break;
            }

            IndexInternalNode<T> node(page->GetRawData());
            size_t index = node.FindSlot(key, comp_);
            page_id_t child_id = node.GetChildId(index);

            bpm_->UnpinPage(curr_page_id, false);
            curr_page_id = child_id;
        }
        return path;
    }

    // Walks back up the path inserting the separator into each parent,
    // splitting parents that are full. An empty path means the node that just
    // split was the root.
    void InsertIntoParents(
            const T& key,
            std::vector<page_id_t>& path,
            Separator separator) {
        while (true) {
            if (path.empty()) {
                CreateInternalRoot(separator);
                return;
            }

            page_id_t parent_id = path.back();
            path.pop_back();

            Page* parent_page = bpm_->FetchPage(parent_id);
            IndexInternalNode<T> parent(parent_page->GetRawData());

            // The same descent that found the leaf picks the slot here.
            size_t index = parent.FindSlot(key, comp_);
            if (parent.InsertSeparator(index, separator.key, separator.left_id, separator.right_id)) {
                bpm_->UnpinPage(parent_id, true);
                return;
            }
            bpm_->UnpinPage(parent_id, false);

            separator = SplitInternal(parent_id, index, separator);
        }
    }

    // Splits a full leaf, including the entry that did not fit, into the
    // original page and a new right sibling. The right leaf's first key is
    // copied up as the separator.
    Separator SplitLeaf(page_id_t leaf_id, const T& key, RecordId record_id) {
        Page* left_page = bpm_->FetchPage(leaf_id);
        IndexLeafNode<T> left(left_page->GetRawData());

        size_t size = left.Size();
        std::vector<LeafEntry> entries;
        entries.reserve(size + 1);
        for (size_t i = 0; i < size; i++) {
            entries.push_back(LeafEntry{left.GetKey(i), left.GetRecordId(i)});
        }
        size_t new_index = left.FindSlot(key, comp_);
        entries.insert(entries.begin() + new_index, LeafEntry{key, record_id});

        std::vector<size_t> entry_sizes;
        entry_sizes.reserve(entries.size());
        for (const LeafEntry& entry : entries) {
            entry_sizes.push_back(
                    IndexLeafNode<T>::EntryBytes(KeySerializer<T>::Size(entry.key)));
        }

        // The first split_index entries stay left. Both sides get at least one.
        size_t split_index = std::clamp<size_t>(
                HalfwayIndex(entry_sizes) + 1, 1, entries.size() - 1);

        page_id_t next_id = left.Next();

        Page* right_page = bpm_->CreatePage();
        page_id_t right_id = right_page->id_;
        IndexLeafNode<T>::Format(right_page->GetRawData(), right_id, leaf_id, next_id);
        IndexLeafNode<T> right(right_page->GetRawData());

        left.Clear();
        left.SetNext(right_id);
        for (size_t i = 0; i < split_index; i++) {
            if (!left.Insert(i, entries[i].key, entries[i].record_id)) {
                throw std::logic_error("Left half of leaf split does not fit");
            }
        }
        for (size_t i = split_index; i < entries.size(); i++) {
            if (!right.Insert(i - split_index, entries[i].key, entries[i].record_id)) {
                throw std::logic_error("Right half of leaf split does not fit");
            }
        }

        if (next_id != INVALID_PAGE_ID) {
            Page* next_page = bpm_->FetchPage(next_id);
            IndexLeafNode<T> next(next_page->GetRawData());
            next.SetPrevious(right_id);
            bpm_->UnpinPage(next_id, true);
        }

        bpm_->UnpinPage(leaf_id, true);
        bpm_->UnpinPage(right_id, true);
        return Separator{entries[split_index].key, leaf_id, right_id};
    }

    // Splits a full internal node, including the pending separator, into the
    // original page and a new right sibling. The middle key is moved up (it is
    // kept in neither half).
    Separator SplitInternal(page_id_t node_id, size_t child_index, const Separator& incoming) {
        Page* left_page = bpm_->FetchPage(node_id);
        IndexInternalNode<T> left(left_page->GetRawData());

        size_t size = left.Size();
        std::vector<InternalEntry> entries;
        entries.reserve(size + 1);
        for (size_t i = 0; i < size; i++) {
            entries.push_back(InternalEntry{left.GetChildId(i), left.GetKey(i)});
        }
        page_id_t rightmost_id = left.GetChildId(size);

        // Apply the pending separator exactly as InsertSeparator would.
        entries.insert(entries.begin() + child_index,
                       InternalEntry{incoming.left_id, incoming.key});
        if (child_index + 1 < entries.size()) {
            entries[child_index + 1].child_id = incoming.right_id;
        } else {
            rightmost_id = incoming.right_id;
        }

        std::vector<size_t> entry_sizes;
        entry_sizes.reserve(entries.size());
        for (const InternalEntry& entry : entries) {
            entry_sizes.push_back(
                    IndexInternalNode<T>::EntryBytes(KeySerializer<T>::Size(entry.key)));
        }

        // Entry middle_index moves up. Entries before it stay left, entries
        // after it go right. Both sides keep at least one key.
        assert(entries.size() >= 3);
        size_t middle_index = std::clamp<size_t>(
                HalfwayIndex(entry_sizes), 1, entries.size() - 2);

        Page* right_page = bpm_->CreatePage();
        page_id_t right_id = right_page->id_;
        IndexInternalNode<T>::Format(right_page->GetRawData(), right_id, rightmost_id);
        IndexInternalNode<T> right(right_page->GetRawData());

        // The moved-up entry's child becomes the left node's rightmost child.
        left.Clear();
        left.SetChildId(0, entries[middle_index].child_id);
        for (size_t i = 0; i < middle_index; i++) {
            if (!left.Insert(i, entries[i].child_id, entries[i].key)) {
                throw std::logic_error("Left half of internal split does not fit");
            }
        }
        for (size_t i = middle_index + 1; i < entries.size(); i++) {
            if (!right.Insert(i - middle_index - 1, entries[i].child_id, entries[i].key)) {
                throw std::logic_error("Right half of internal split does not fit");
            }
        }

        bpm_->UnpinPage(node_id, true);
        bpm_->UnpinPage(right_id, true);
        return Separator{entries[middle_index].key, node_id, right_id};
    }

    // Smallest index whose running byte total reaches half of the overall total.
    static size_t HalfwayIndex(const std::vector<size_t>& entry_sizes) {
        size_t total = 0;
        for (size_t entry_size : entry_sizes) {
            total += entry_size;
        }

        size_t running = 0;
        for (size_t i = 0; i < entry_sizes.size(); i++) {
            running += entry_sizes[i];
            if (running * 2 >= total) {
                return i;
            }
        }
        return entry_sizes.size() - 1;
    }

    page_id_t root_page_id_;
    std::shared_ptr<BufferPoolManager> bpm_;
    KeyComparator<T> comp_;
};

} // namespace storage
