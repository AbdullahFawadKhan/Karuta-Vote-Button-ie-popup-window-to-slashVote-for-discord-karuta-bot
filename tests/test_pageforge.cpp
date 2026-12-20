#include "bplus_tree.hpp"
#include "buffer_pool.hpp"
#include "extendible_hash.hpp"
#include "policies.hpp"

#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

pageforge::Stats RunTiny(const std::string& policy_name) {
    const std::vector<pageforge::Access> tiny = {
        {1, 'R'}, {2, 'R'}, {3, 'W'}, {1, 'R'}, {4, 'R'}, {2, 'R'},
        {5, 'W'}, {1, 'R'}, {2, 'R'}, {3, 'R'}, {4, 'W'}, {5, 'R'},
        {1, 'R'}, {6, 'R'}, {2, 'R'}, {1, 'W'}, {3, 'R'}, {7, 'R'},
        {1, 'R'}, {2, 'R'}, {3, 'R'}, {4, 'R'}, {5, 'R'}, {1, 'R'},
    };
    auto policy = pageforge::CreatePolicy(policy_name, 3);
    pageforge::BufferPool pool(3, std::move(policy));
    for (const auto& a : tiny) {
        pool.ProcessAccess(a.page, a.op);
    }
    return pool.stats();
}

} // namespace

TEST(TinyTraceTest, LRUMatchesExpected) {
    auto s = RunTiny("lru");
    EXPECT_EQ(s.hits, 4u);
    EXPECT_EQ(s.misses, 20u);
    EXPECT_EQ(s.evictions, 17u);
    EXPECT_EQ(s.writebacks, 4u);
}

TEST(TinyTraceTest, ClockMatchesExpected) {
    auto s = RunTiny("clock");
    EXPECT_EQ(s.hits, 3u);
    EXPECT_EQ(s.misses, 21u);
    EXPECT_EQ(s.evictions, 18u);
    EXPECT_EQ(s.writebacks, 4u);
}

TEST(TinyTraceTest, LRU2MatchesExpected) {
    auto s = RunTiny("lru2");
    EXPECT_EQ(s.hits, 9u);
    EXPECT_EQ(s.misses, 15u);
    EXPECT_EQ(s.evictions, 12u);
    EXPECT_EQ(s.writebacks, 3u);
}

TEST(TinyTraceTest, ARCMatchesExpected) {
    auto s = RunTiny("arc");
    EXPECT_EQ(s.hits, 6u);
    EXPECT_EQ(s.misses, 18u);
    EXPECT_EQ(s.evictions, 15u);
    EXPECT_EQ(s.writebacks, 4u);
}

TEST(PolicyEdgeCases, SingleFrameDirtyWriteback) {
    auto policy = pageforge::CreatePolicy("lru", 1);
    pageforge::BufferPool pool(1, std::move(policy));
    pool.ProcessAccess(10, 'W');
    pool.ProcessAccess(10, 'R');
    pool.ProcessAccess(20, 'R');
    EXPECT_EQ(pool.stats().hits, 1u);
    EXPECT_EQ(pool.stats().misses, 2u);
    EXPECT_EQ(pool.stats().evictions, 1u);
    EXPECT_EQ(pool.stats().writebacks, 1u);
}

TEST(ExtendibleHashTest, TinyOpsStructureAndOps) {
    pageforge::ExtendibleHashIndex idx;
    std::vector<pageforge::Access> trace;
    idx.Insert(4, trace);
    idx.Insert(8, trace);
    idx.Insert(12, trace);
    idx.Insert(16, trace);
    idx.Insert(20, trace);
    idx.Insert(1, trace);
    idx.Insert(3, trace);
    EXPECT_TRUE(idx.Get(12, trace));
    EXPECT_FALSE(idx.Get(5, trace));
    EXPECT_TRUE(idx.Delete(8, trace));
    EXPECT_FALSE(idx.Get(8, trace));
    EXPECT_EQ(idx.FormatStats(), "hash,3,4,2,2,1,30");
}

TEST(BPlusTreeTest, TinyOpsStructureAndOps) {
    pageforge::BPlusTreeIndex idx;
    std::vector<pageforge::Access> trace;
    for (int64_t k = 1; k <= 17; ++k) {
        idx.Insert(k, trace);
    }
    EXPECT_TRUE(idx.Get(9, trace));
    EXPECT_EQ(idx.RangeScan(5, 12, trace), 8u);
    EXPECT_TRUE(idx.Delete(6, trace));
    EXPECT_FALSE(idx.Get(6, trace));
    EXPECT_EQ(idx.FormatStats(), "btree,3,9,5,1,1,8,56");
}

TEST(BPlusTreeTest, DuplicateInsertNoOp) {
    pageforge::BPlusTreeIndex idx;
    std::vector<pageforge::Access> trace;
    idx.Insert(42, trace);
    idx.Insert(42, trace);
    EXPECT_EQ(idx.stats().leaf_splits, 0u);
    EXPECT_EQ(idx.stats().nodes, 1u);
    EXPECT_TRUE(idx.Get(42, trace));
}
