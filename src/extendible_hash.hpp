#pragma once

#include "buffer_pool.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace pageforge {

struct HashStats {
    int global_depth = 1;
    size_t buckets = 2;
    uint64_t splits = 0;
    uint64_t doublings = 0;
    uint64_t gets_found = 0;
    uint64_t accesses = 0;
};

class ExtendibleHashIndex {
public:
    static constexpr size_t kBucketCapacity = 4;

    ExtendibleHashIndex();

    void Insert(int64_t key, std::vector<Access>& trace);
    bool Get(int64_t key, std::vector<Access>& trace);
    bool Delete(int64_t key, std::vector<Access>& trace);

    const HashStats& stats() const { return stats_; }
    std::string FormatStats() const;

private:
    struct Bucket {
        PageId page_id;
        int local_depth;
        std::vector<int64_t> keys;
    };

    size_t DirIndex(int64_t key) const;
    void Record(PageId page, char op, std::vector<Access>& trace);

    int global_depth_ = 1;
    std::vector<size_t> dir_; // maps low global_depth bits -> index in buckets_
    std::vector<Bucket> buckets_;
    PageId next_page_id_ = 3; // 0 = dir, 1 = bucket0, 2 = bucket1
    HashStats stats_;
};

} // namespace pageforge
