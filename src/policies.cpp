#include "policies.hpp"

#include <algorithm>
#include <stdexcept>

namespace pageforge {

// ---------- LRU ----------

LRUPolicy::LRUPolicy(size_t capacity) : capacity_(capacity) {}

void LRUPolicy::RecordAccess(PageId p) {
    auto it = pos_.find(p);
    if (it != pos_.end()) {
        order_.splice(order_.begin(), order_, it->second);
    } else {
        order_.push_front(p);
        pos_[p] = order_.begin();
    }
}

PageId LRUPolicy::Evict() {
    if (order_.empty()) {
        throw std::runtime_error("LRUPolicy::Evict called on empty pool");
    }
    return order_.back();
}

void LRUPolicy::Remove(PageId p) {
    auto it = pos_.find(p);
    if (it != pos_.end()) {
        order_.erase(it->second);
        pos_.erase(it);
    }
}

size_t LRUPolicy::Size() const {
    return pos_.size();
}

// ---------- Clock ----------

ClockPolicy::ClockPolicy(size_t capacity)
    : capacity_(capacity), frames_(capacity) {}

void ClockPolicy::RecordAccess(PageId p) {
    auto it = slot_of_.find(p);
    if (it != slot_of_.end()) {
        frames_[it->second].ref = true;
        return;
    }

    size_t target = capacity_;
    if (has_evicted_slot_) {
        target = evicted_slot_;
        has_evicted_slot_ = false;
        hand_ = (target + 1) % capacity_;
    } else {
        for (size_t i = 0; i < capacity_; ++i) {
            if (!frames_[i].occupied) {
                target = i;
                break;
            }
        }
    }

    if (target >= capacity_) {
        throw std::runtime_error("ClockPolicy::RecordAccess called with no free frame");
    }

    frames_[target] = Frame{p, true, true};
    slot_of_[p] = target;
    ++count_;
}

PageId ClockPolicy::Evict() {
    if (count_ == 0 || capacity_ == 0) {
        throw std::runtime_error("ClockPolicy::Evict called on empty pool");
    }

    while (true) {
        Frame& f = frames_[hand_];
        if (!f.occupied) {
            hand_ = (hand_ + 1) % capacity_;
            continue;
        }
        if (f.ref) {
            f.ref = false;
            hand_ = (hand_ + 1) % capacity_;
        } else {
            evicted_slot_ = hand_;
            has_evicted_slot_ = true;
            return f.page;
        }
    }
}

void ClockPolicy::Remove(PageId p) {
    auto it = slot_of_.find(p);
    if (it == slot_of_.end()) {
        return;
    }
    size_t idx = it->second;
    frames_[idx].occupied = false;
    frames_[idx].ref = false;
    frames_[idx].page = -1;
    slot_of_.erase(it);
    --count_;
}

size_t ClockPolicy::Size() const {
    return count_;
}

// ---------- LRU-2 ----------

LRU2Policy::LRU2Policy(size_t capacity) : capacity_(capacity) {}

void LRU2Policy::RecordAccess(PageId p) {
    uint64_t t = clock_++;
    auto it = history_.find(p);
    if (it == history_.end()) {
        History h;
        h.access_count = 1;
        h.first_time = t;
        h.last_time = t;
        h.second_last_time = 0;
        history_[p] = h;
    } else {
        History& h = it->second;
        h.second_last_time = h.last_time;
        h.last_time = t;
        ++h.access_count;
    }
}

PageId LRU2Policy::Evict() {
    if (history_.empty()) {
        throw std::runtime_error("LRU2Policy::Evict called on empty pool");
    }

    bool have_cold = false;
    PageId cold_victim = -1;
    uint64_t cold_time = 0;

    bool have_warm = false;
    PageId warm_victim = -1;
    uint64_t warm_time = 0;

    for (const auto& [page, h] : history_) {
        if (h.access_count < 2) {
            if (!have_cold || h.first_time < cold_time) {
                have_cold = true;
                cold_victim = page;
                cold_time = h.first_time;
            }
        } else {
            if (!have_warm || h.second_last_time < warm_time) {
                have_warm = true;
                warm_victim = page;
                warm_time = h.second_last_time;
            }
        }
    }

    return have_cold ? cold_victim : warm_victim;
}

void LRU2Policy::Remove(PageId p) {
    history_.erase(p);
}

size_t LRU2Policy::Size() const {
    return history_.size();
}

// ---------- ARC (Megiddo & Modha 2003) ----------

ARCPolicy::ARCPolicy(size_t capacity) : capacity_(capacity) {}

void ARCPolicy::EraseFromList(Where w, std::list<PageId>::iterator it) {
    switch (w) {
        case Where::T1: t1_.erase(it); break;
        case Where::T2: t2_.erase(it); break;
        case Where::B1: b1_.erase(it); break;
        case Where::B2: b2_.erase(it); break;
    }
}

void ARCPolicy::PushMRU(PageId page, Where w) {
    std::list<PageId>* lst = nullptr;
    switch (w) {
        case Where::T1: lst = &t1_; break;
        case Where::T2: lst = &t2_; break;
        case Where::B1: lst = &b1_; break;
        case Where::B2: lst = &b2_; break;
    }
    lst->push_front(page);
    map_[page] = Entry{w, lst->begin()};
}

PageId ARCPolicy::ChooseVictim(bool x_in_b2) const {
    if (!t1_.empty() &&
        (static_cast<double>(t1_.size()) > p_ ||
         (x_in_b2 && static_cast<double>(t1_.size()) == p_))) {
        return t1_.back();
    }
    if (!t2_.empty()) {
        return t2_.back();
    }
    if (!t1_.empty()) {
        return t1_.back();
    }
    throw std::runtime_error("ARCPolicy::ChooseVictim called on empty pool");
}

void ARCPolicy::RecordAccess(PageId p) {
    has_pending_ = false;
    auto it = map_.find(p);

    // Case I: Resident hit in T1 or T2 -> move to MRU of T2.
    if (it != map_.end() && (it->second.where == Where::T1 || it->second.where == Where::T2)) {
        Where w = it->second.where;
        EraseFromList(w, it->second.it);
        map_.erase(it);
        PushMRU(p, Where::T2);
        return;
    }

    // Case II: Ghost hit in B1 -> adapt p upward and load to MRU of T2.
    if (it != map_.end() && it->second.where == Where::B1) {
        EraseFromList(Where::B1, it->second.it);
        map_.erase(it);
        PushMRU(p, Where::T2);
        return;
    }

    // Case III: Ghost hit in B2 -> adapt p downward and load to MRU of T2.
    if (it != map_.end() && it->second.where == Where::B2) {
        EraseFromList(Where::B2, it->second.it);
        map_.erase(it);
        PushMRU(p, Where::T2);
        return;
    }

    // Case IV: Complete miss -> adjust ghost lists if needed before inserting into T1.
    size_t l1 = t1_.size() + b1_.size();
    if (l1 == capacity_) {
        if (t1_.size() < capacity_ && !b1_.empty()) {
            PageId old = b1_.back();
            b1_.pop_back();
            map_.erase(old);
        }
    } else if (l1 < capacity_) {
        size_t total = t1_.size() + t2_.size() + b1_.size() + b2_.size();
        if (total >= 2 * capacity_ && !b2_.empty()) {
            PageId old = b2_.back();
            b2_.pop_back();
            map_.erase(old);
        }
    }

    PushMRU(p, Where::T1);
}

PageId ARCPolicy::Evict() {
    bool x_in_b2 = false;
    bool x_in_b1 = false;

    if (has_pending_) {
        auto it = map_.find(pending_);
        if (it != map_.end()) {
            if (it->second.where == Where::B1) {
                x_in_b1 = true;
                double delta = std::max(static_cast<double>(b2_.size()) / std::max<size_t>(1, b1_.size()), 1.0);
                p_ = std::min(static_cast<double>(capacity_), p_ + delta);
            } else if (it->second.where == Where::B2) {
                x_in_b2 = true;
                double delta = std::max(static_cast<double>(b1_.size()) / std::max<size_t>(1, b2_.size()), 1.0);
                p_ = std::max(0.0, p_ - delta);
            }
        }
    }

    // Note: Case IV(A) when |T1| == c: evict LRU of T1 (dropped, not moved to B1?
    // Wait: in Megiddo & Modha, when |T1| == c, B1 is empty and LRU(T1) is deleted).
    (void)x_in_b1;
    if (!x_in_b1 && !x_in_b2 && t1_.size() == capacity_ && b1_.empty()) {
        return t1_.back();
    }
    return ChooseVictim(x_in_b2);
}

void ARCPolicy::Remove(PageId p) {
    auto it = map_.find(p);
    if (it == map_.end()) {
        return;
    }
    Where w = it->second.where;
    if (w != Where::T1 && w != Where::T2) {
        return;
    }

    // Special Case IV(A): |T1| == c and B1 is empty -> drop LRU of T1 completely.
    bool pending_is_ghost = false;
    if (has_pending_) {
        auto pit = map_.find(pending_);
        if (pit != map_.end() && (pit->second.where == Where::B1 || pit->second.where == Where::B2)) {
            pending_is_ghost = true;
        }
    }

    if (w == Where::T1 && t1_.size() == capacity_ && b1_.empty() && !pending_is_ghost) {
        EraseFromList(w, it->second.it);
        map_.erase(it);
        return;
    }

    // Move evicted resident page into corresponding ghost list.
    EraseFromList(w, it->second.it);
    map_.erase(it);
    PushMRU(p, (w == Where::T1) ? Where::B1 : Where::B2);
}

size_t ARCPolicy::Size() const {
    return t1_.size() + t2_.size();
}

std::unique_ptr<ReplacementPolicy> CreatePolicy(const std::string& name, size_t capacity) {
    if (name == "lru") return std::make_unique<LRUPolicy>(capacity);
    if (name == "clock") return std::make_unique<ClockPolicy>(capacity);
    if (name == "lru2") return std::make_unique<LRU2Policy>(capacity);
    if (name == "arc") return std::make_unique<ARCPolicy>(capacity);
    throw std::invalid_argument("Unknown policy: " + name);
}

} // namespace pageforge
