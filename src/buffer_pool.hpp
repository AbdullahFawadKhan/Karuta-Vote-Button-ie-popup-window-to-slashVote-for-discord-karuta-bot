#pragma once

#include "policy.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace pageforge {

struct Access {
    PageId page;
    char op; // 'R' or 'W'
};

struct Stats {
    uint64_t hits = 0;
    uint64_t misses = 0;
    uint64_t evictions = 0;
    uint64_t writebacks = 0;

    double hit_ratio() const {
        uint64_t total = hits + misses;
        return total == 0 ? 0.0 : static_cast<double>(hits) / static_cast<double>(total);
    }
};

class BufferPool {
public:
    BufferPool(size_t frames, std::unique_ptr<ReplacementPolicy> policy);

    void ProcessAccess(PageId page, char op);
    const Stats& stats() const { return stats_; }
    size_t frames() const { return frames_; }
    ReplacementPolicy& policy() { return *policy_; }

    // Optional observer invoked on every eviction (step_index, victim_page, was_dirty, requested_page).
    using EvictHook = std::function<void(uint64_t, PageId, bool, PageId)>;
    void set_evict_hook(EvictHook hook) { evict_hook_ = std::move(hook); }

private:
    size_t frames_;
    std::unique_ptr<ReplacementPolicy> policy_;
    std::unordered_map<PageId, bool> dirty_; // resident pages -> dirty flag
    Stats stats_;
    uint64_t step_ = 0;
    EvictHook evict_hook_;
};

std::vector<Access> LoadTraceFile(const std::string& path);
std::string FormatStatsLine(const std::string& policy_name, size_t frames, const Stats& s);

} // namespace pageforge
