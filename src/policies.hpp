#pragma once

#include "policy.hpp"

#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace pageforge {

class LRUPolicy : public ReplacementPolicy {
public:
    explicit LRUPolicy(size_t capacity);
    void RecordAccess(PageId p) override;
    PageId Evict() override;
    void Remove(PageId p) override;
    size_t Size() const override;

private:
    size_t capacity_;
    std::list<PageId> order_; // front = MRU, back = LRU
    std::unordered_map<PageId, std::list<PageId>::iterator> pos_;
};

class ClockPolicy : public ReplacementPolicy {
public:
    explicit ClockPolicy(size_t capacity);
    void RecordAccess(PageId p) override;
    PageId Evict() override;
    void Remove(PageId p) override;
    size_t Size() const override;

private:
    struct Frame {
        PageId page = -1;
        bool ref = false;
        bool occupied = false;
    };

    size_t capacity_;
    std::vector<Frame> frames_;
    std::unordered_map<PageId, size_t> slot_of_;
    size_t hand_ = 0;
    size_t count_ = 0;
    bool has_evicted_slot_ = false;
    size_t evicted_slot_ = 0;
};

class LRU2Policy : public ReplacementPolicy {
public:
    explicit LRU2Policy(size_t capacity);
    void RecordAccess(PageId p) override;
    PageId Evict() override;
    void Remove(PageId p) override;
    size_t Size() const override;

private:
    struct History {
        int access_count = 0;
        uint64_t first_time = 0;
        uint64_t last_time = 0;
        uint64_t second_last_time = 0;
    };

    size_t capacity_;
    uint64_t clock_ = 0;
    std::unordered_map<PageId, History> history_;
};

class ARCPolicy : public ReplacementPolicy {
public:
    explicit ARCPolicy(size_t capacity);
    void RecordAccess(PageId p) override;
    PageId Evict() override;
    void Remove(PageId p) override;
    size_t Size() const override;

    // Optional hook so BufferPool can notify ARC of the incoming miss key
    // before calling Evict() when implementing Megiddo & Modha's Replace(x, p).
    void SetPendingPage(PageId p) { pending_ = p; has_pending_ = true; }
    double target_p() const { return p_; }
    size_t t1_size() const { return t1_.size(); }
    size_t t2_size() const { return t2_.size(); }
    size_t b1_size() const { return b1_.size(); }
    size_t b2_size() const { return b2_.size(); }

private:
    enum class Where { T1, T2, B1, B2 };

    struct Entry {
        Where where;
        std::list<PageId>::iterator it;
    };

    void EraseFromList(Where w, std::list<PageId>::iterator it);
    void PushMRU(PageId page, Where w);
    PageId ChooseVictim(bool x_in_b2) const;

    size_t capacity_;
    double p_ = 0.0;
    std::list<PageId> t1_;
    std::list<PageId> t2_;
    std::list<PageId> b1_;
    std::list<PageId> b2_;
    std::unordered_map<PageId, Entry> map_;

    bool has_pending_ = false;
    PageId pending_ = -1;
};

std::unique_ptr<ReplacementPolicy> CreatePolicy(const std::string& name, size_t capacity);

} // namespace pageforge
