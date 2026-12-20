#include "buffer_pool.hpp"
#include "policies.hpp"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace pageforge {

BufferPool::BufferPool(size_t frames, std::unique_ptr<ReplacementPolicy> policy)
    : frames_(frames), policy_(std::move(policy)) {
    if (frames_ == 0) {
        throw std::invalid_argument("BufferPool requires at least 1 frame");
    }
}

void BufferPool::ProcessAccess(PageId page, char op) {
    uint64_t cur_step = step_++;
    auto it = dirty_.find(page);
    if (it != dirty_.end()) {
        ++stats_.hits;
        policy_->RecordAccess(page);
        if (op == 'W') {
            it->second = true;
        }
        return;
    }

    ++stats_.misses;

    // Give ARC visibility into the upcoming miss page before choosing a victim.
    if (auto* arc = dynamic_cast<ARCPolicy*>(policy_.get())) {
        arc->SetPendingPage(page);
    }

    if (dirty_.size() >= frames_) {
        PageId victim = policy_->Evict();
        ++stats_.evictions;

        bool was_dirty = false;
        auto vit = dirty_.find(victim);
        if (vit != dirty_.end()) {
            was_dirty = vit->second;
            if (was_dirty) {
                ++stats_.writebacks;
            }
            dirty_.erase(vit);
        }
        policy_->Remove(victim);

        if (evict_hook_) {
            evict_hook_(cur_step, victim, was_dirty, page);
        }
    }

    dirty_[page] = (op == 'W');
    policy_->RecordAccess(page);
}

std::vector<Access> LoadTraceFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("Failed to open trace file: " + path);
    }

    std::vector<Access> accesses;
    std::string line;
    while (std::getline(in, line)) {
        size_t start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos || line[start] == '#') {
            continue;
        }
        std::istringstream iss(line.substr(start));
        PageId page = 0;
        char op = 0;
        if (!(iss >> page >> op)) {
            throw std::runtime_error("Malformed trace line: " + line);
        }
        if (op != 'R' && op != 'W') {
            throw std::runtime_error("Invalid op in trace line: " + line);
        }
        accesses.push_back(Access{page, op});
    }
    return accesses;
}

std::string FormatStatsLine(const std::string& policy_name, size_t frames, const Stats& s) {
    std::ostringstream oss;
    oss << policy_name << ','
        << frames << ','
        << s.hits << ','
        << s.misses << ','
        << s.evictions << ','
        << s.writebacks << ','
        << std::fixed << std::setprecision(4) << s.hit_ratio();
    return oss.str();
}

} // namespace pageforge
