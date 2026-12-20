#include "bplus_tree.hpp"

#include <algorithm>
#include <sstream>

namespace pageforge {

BPlusTreeIndex::BPlusTreeIndex() {
    nodes_.push_back(Node{1, true, {}, {}, kNoNode});
    root_ = 0;
    next_page_id_ = 2;
    stats_.height = 1;
    stats_.nodes = 1;
}

size_t BPlusTreeIndex::NewNode(bool is_leaf) {
    size_t idx = nodes_.size();
    nodes_.push_back(Node{next_page_id_++, is_leaf, {}, {}, kNoNode});
    stats_.nodes = nodes_.size();
    return idx;
}

void BPlusTreeIndex::Record(PageId page, char op, std::vector<Access>& trace) {
    trace.push_back(Access{page, op});
    ++stats_.accesses;
}

size_t BPlusTreeIndex::ChooseChild(const Node& internal, int64_t key) const {
    // Count keys <= key.
    size_t i = 0;
    while (i < internal.keys.size() && internal.keys[i] <= key) {
        ++i;
    }
    return i;
}

void BPlusTreeIndex::Insert(int64_t key, std::vector<Access>& trace) {
    std::vector<size_t> path;
    size_t cur = root_;
    while (!nodes_[cur].is_leaf) {
        Record(nodes_[cur].page_id, 'R', trace);
        path.push_back(cur);
        size_t ci = ChooseChild(nodes_[cur], key);
        cur = nodes_[cur].children[ci];
    }

    Record(nodes_[cur].page_id, 'W', trace);
    auto& leaf_keys = nodes_[cur].keys;
    auto lb = std::lower_bound(leaf_keys.begin(), leaf_keys.end(), key);
    if (lb != leaf_keys.end() && *lb == key) {
        return; // duplicate key
    }
    leaf_keys.insert(lb, key);

    if (leaf_keys.size() <= kMaxKeys) {
        return;
    }

    // Leaf split: left keeps first 3 keys, right takes last 2 keys.
    size_t right_idx = NewNode(true);
    {
        Node& left = nodes_[cur];
        Node& right = nodes_[right_idx];
        right.keys.assign(left.keys.begin() + 3, left.keys.end());
        left.keys.resize(3);
        right.next_leaf = left.next_leaf;
        left.next_leaf = right_idx;
    }
    ++stats_.leaf_splits;
    Record(nodes_[right_idx].page_id, 'W', trace);

    int64_t sep = nodes_[right_idx].keys[0];
    size_t left_child = cur;
    size_t right_child = right_idx;

    while (!path.empty()) {
        size_t parent_idx = path.back();
        path.pop_back();
        Record(nodes_[parent_idx].page_id, 'W', trace);

        // Insert separator after pointer to left_child.
        size_t pos = 0;
        while (pos < nodes_[parent_idx].children.size() &&
               nodes_[parent_idx].children[pos] != left_child) {
            ++pos;
        }
        nodes_[parent_idx].keys.insert(nodes_[parent_idx].keys.begin() + static_cast<std::ptrdiff_t>(pos), sep);
        nodes_[parent_idx].children.insert(nodes_[parent_idx].children.begin() + static_cast<std::ptrdiff_t>(pos + 1), right_child);

        if (nodes_[parent_idx].keys.size() <= kMaxKeys) {
            return;
        }

        // Internal split: left keeps first 2 keys (3 children), middle key[2] moves up,
        // right gets last 2 keys (3 children).
        int64_t up_key = nodes_[parent_idx].keys[2];
        size_t new_right_idx = NewNode(false);
        {
            Node& parent = nodes_[parent_idx];
            Node& rnode = nodes_[new_right_idx];
            rnode.keys.assign(parent.keys.begin() + 3, parent.keys.end());
            rnode.children.assign(parent.children.begin() + 3, parent.children.end());
            parent.keys.resize(2);
            parent.children.resize(3);
        }
        ++stats_.internal_splits;
        Record(nodes_[new_right_idx].page_id, 'W', trace);

        sep = up_key;
        left_child = parent_idx;
        right_child = new_right_idx;
    }

    // Root split: create a new root with 1 key and 2 children.
    size_t new_root_idx = NewNode(false);
    nodes_[new_root_idx].keys.push_back(sep);
    nodes_[new_root_idx].children.push_back(left_child);
    nodes_[new_root_idx].children.push_back(right_child);
    root_ = new_root_idx;
    ++stats_.height;
    Record(nodes_[new_root_idx].page_id, 'W', trace);
}

bool BPlusTreeIndex::Get(int64_t key, std::vector<Access>& trace) {
    size_t cur = root_;
    while (!nodes_[cur].is_leaf) {
        Record(nodes_[cur].page_id, 'R', trace);
        size_t ci = ChooseChild(nodes_[cur], key);
        cur = nodes_[cur].children[ci];
    }
    Record(nodes_[cur].page_id, 'R', trace);
    bool found = std::binary_search(nodes_[cur].keys.begin(), nodes_[cur].keys.end(), key);
    if (found) {
        ++stats_.gets_found;
    }
    return found;
}

bool BPlusTreeIndex::Delete(int64_t key, std::vector<Access>& trace) {
    size_t cur = root_;
    while (!nodes_[cur].is_leaf) {
        Record(nodes_[cur].page_id, 'R', trace);
        size_t ci = ChooseChild(nodes_[cur], key);
        cur = nodes_[cur].children[ci];
    }
    auto& leaf_keys = nodes_[cur].keys;
    auto lb = std::lower_bound(leaf_keys.begin(), leaf_keys.end(), key);
    if (lb != leaf_keys.end() && *lb == key) {
        leaf_keys.erase(lb);
        Record(nodes_[cur].page_id, 'W', trace);
        return true;
    }
    Record(nodes_[cur].page_id, 'R', trace);
    return false;
}

uint64_t BPlusTreeIndex::RangeScan(int64_t lo, int64_t hi, std::vector<Access>& trace) {
    size_t cur = root_;
    while (!nodes_[cur].is_leaf) {
        Record(nodes_[cur].page_id, 'R', trace);
        size_t ci = ChooseChild(nodes_[cur], lo);
        cur = nodes_[cur].children[ci];
    }

    uint64_t count = 0;
    while (cur != kNoNode) {
        Record(nodes_[cur].page_id, 'R', trace);
        bool stop = false;
        for (int64_t k : nodes_[cur].keys) {
            if (k > hi) {
                stop = true;
                break;
            }
            if (k >= lo) {
                ++count;
            }
        }
        if (stop) {
            break;
        }
        cur = nodes_[cur].next_leaf;
    }

    stats_.range_keys += count;
    return count;
}

std::string BPlusTreeIndex::FormatStats() const {
    std::ostringstream oss;
    oss << "btree,"
        << stats_.height << ','
        << stats_.nodes << ','
        << stats_.leaf_splits << ','
        << stats_.internal_splits << ','
        << stats_.gets_found << ','
        << stats_.range_keys << ','
        << stats_.accesses;
    return oss.str();
}

} // namespace pageforge
