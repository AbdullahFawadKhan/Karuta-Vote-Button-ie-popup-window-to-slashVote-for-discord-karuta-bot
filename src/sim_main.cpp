#include "buffer_pool.hpp"
#include "policies.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Usage: " << argv[0] << " <trace_file> <frames> <policy>\n"
                  << "  policy = lru | clock | lru2 | arc\n";
        return 1;
    }

    try {
        std::string trace_file = argv[1];
        size_t frames = static_cast<size_t>(std::stoull(argv[2]));
        std::string policy_name = argv[3];

        auto accesses = pageforge::LoadTraceFile(trace_file);
        auto policy = pageforge::CreatePolicy(policy_name, frames);
        pageforge::BufferPool pool(frames, std::move(policy));

        for (const auto& a : accesses) {
            pool.ProcessAccess(a.page, a.op);
        }

        std::cout << pageforge::FormatStatsLine(policy_name, frames, pool.stats()) << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}
