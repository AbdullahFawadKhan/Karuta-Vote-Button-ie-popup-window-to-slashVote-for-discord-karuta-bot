#pragma once

#include "buffer_pool.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace pageforge {

struct BTreeStats {
    int height = 1;
    size_t nodes = 1;
    uint64_t leaf_splits = 0;
    uint64_t internal_splits = 0;
    uint64_t gets_found = 0;
    uint64_t range_keys = 0;
    uint64_t accesses = 0;
};

class BPlusTreeIndex {
public:
    static constexpr size_t kMaxKeys = 4;

    BPlusTreeIndex();

    void Insert(int64_t key, std::vector<Access>& trace);
    bool Get(int64_t key, std::vector<Access>& trace);
    bool Delete(int64_t key, std::vector<Access>& trace);
    uint64_t RangeScan(int64_t lo, int64_t hi, std::vector<Access>& trace);

    const BTreeStats& stats() const { return stats_; }
    std::string FormatStats() const;

private:
    struct Node {
        PageId page_id;
        bool is_leaf;
        std::vector<int64_t> keys;
        std::vector<size_t> children; // indices into nodes_ (internal nodes only)
        size_t next_leaf = static_cast<size_t>(-1); // index into nodes_ (leaf nodes only)
    };

    static constexpr size_t kNoNode = static_cast<size_t>(-1);

    size_t NewNode(bool is_leaf);
    void Record(PageId page, char op, std::vector<Access>& trace);
    size_t ChooseChild(const Node& internal, int64_t key) const;

    std::vector<Node> nodes_;
    size_t root_ = 0;
    PageId next_page_id_ = 2; // root is empty leaf on page 1
    BTreeStats stats_;
};

} // namespace pageforge
