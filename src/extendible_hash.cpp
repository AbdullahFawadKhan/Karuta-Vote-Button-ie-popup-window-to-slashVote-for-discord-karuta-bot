#include "extendible_hash.hpp"

#include <algorithm>
#include <sstream>

namespace pageforge {

ExtendibleHashIndex::ExtendibleHashIndex() {
    global_depth_ = 1;
    dir_ = {0, 1};
    buckets_.push_back(Bucket{1, 1, {}});
    buckets_.push_back(Bucket{2, 1, {}});
    next_page_id_ = 3;
    stats_.global_depth = global_depth_;
    stats_.buckets = buckets_.size();
}

size_t ExtendibleHashIndex::DirIndex(int64_t key) const {
    uint64_t h = static_cast<uint64_t>(key);
    uint64_t mask = (1ULL << global_depth_) - 1ULL;
    return static_cast<size_t>(h & mask);
}

void ExtendibleHashIndex::Record(PageId page, char op, std::vector<Access>& trace) {
    trace.push_back(Access{page, op});
    ++stats_.accesses;
}

void ExtendibleHashIndex::Insert(int64_t key, std::vector<Access>& trace) {
    while (true) {
        Record(0, 'R', trace);
        size_t idx = DirIndex(key);
        size_t b_idx = dir_[idx];
        Bucket& b = buckets_[b_idx];

        if (std::find(b.keys.begin(), b.keys.end(), key) != b.keys.end()) {
            Record(b.page_id, 'W', trace);
            return;
        }

        if (b.keys.size() < kBucketCapacity) {
            b.keys.push_back(key);
            Record(b.page_id, 'W', trace);
            return;
        }

        // Bucket is full: split it and retry from directory read.
        if (b.local_depth == global_depth_) {
            size_t old_size = dir_.size();
            dir_.resize(old_size * 2);
            for (size_t i = 0; i < old_size; ++i) {
                dir_[old_size + i] = dir_[i];
            }
            ++global_depth_;
            ++stats_.doublings;
            stats_.global_depth = global_depth_;
        }

        int split_bit = buckets_[b_idx].local_depth;
        PageId old_page_id = buckets_[b_idx].page_id;
        PageId new_page_id = next_page_id_++;
        size_t new_b_idx = buckets_.size();

        buckets_.push_back(Bucket{new_page_id, split_bit + 1, {}});
        Bucket& old_b = buckets_[b_idx];
        Bucket& new_b = buckets_[new_b_idx];
        old_b.local_depth = split_bit + 1;

        std::vector<int64_t> stay;
        stay.reserve(old_b.keys.size());
        uint64_t bit_mask = 1ULL << split_bit;
        for (int64_t k : old_b.keys) {
            if ((static_cast<uint64_t>(k) & bit_mask) != 0) {
                new_b.keys.push_back(k);
            } else {
                stay.push_back(k);
            }
        }
        old_b.keys = std::move(stay);

        for (size_t d = 0; d < dir_.size(); ++d) {
            if (dir_[d] == b_idx && ((d & bit_mask) != 0)) {
                dir_[d] = new_b_idx;
            }
        }

        ++stats_.splits;
        stats_.buckets = buckets_.size();

        // Exact brief order: W old bucket, W new bucket, W directory.
        Record(old_page_id, 'W', trace);
        Record(new_page_id, 'W', trace);
        Record(0, 'W', trace);
    }
}

bool ExtendibleHashIndex::Get(int64_t key, std::vector<Access>& trace) {
    Record(0, 'R', trace);
    size_t idx = DirIndex(key);
    const Bucket& b = buckets_[dir_[idx]];
    Record(b.page_id, 'R', trace);
    bool found = (std::find(b.keys.begin(), b.keys.end(), key) != b.keys.end());
    if (found) {
        ++stats_.gets_found;
    }
    return found;
}

bool ExtendibleHashIndex::Delete(int64_t key, std::vector<Access>& trace) {
    Record(0, 'R', trace);
    size_t idx = DirIndex(key);
    Bucket& b = buckets_[dir_[idx]];
    auto it = std::find(b.keys.begin(), b.keys.end(), key);
    if (it != b.keys.end()) {
        b.keys.erase(it);
        Record(b.page_id, 'W', trace);
        return true;
    }
    Record(b.page_id, 'R', trace);
    return false;
}

std::string ExtendibleHashIndex::FormatStats() const {
    std::ostringstream oss;
    oss << "hash,"
        << stats_.global_depth << ','
        << stats_.buckets << ','
        << stats_.splits << ','
        << stats_.doublings << ','
        << stats_.gets_found << ','
        << stats_.accesses;
    return oss.str();
}

} // namespace pageforge
