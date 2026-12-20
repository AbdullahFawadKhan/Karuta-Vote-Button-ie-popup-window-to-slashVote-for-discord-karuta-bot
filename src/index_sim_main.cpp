#include "bplus_tree.hpp"
#include "buffer_pool.hpp"
#include "extendible_hash.hpp"
#include "policies.hpp"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

int main(int argc, char* argv[]) {
    if (argc < 5 || argc > 6) {
        std::cerr << "Usage: " << argv[0]
                  << " <ops_file> <hash|btree> <frames> <policy> [--dump]\n";
        return 1;
    }

    try {
        std::string ops_file = argv[1];
        std::string index_type = argv[2];
        size_t frames = static_cast<size_t>(std::stoull(argv[3]));
        std::string policy_name = argv[4];
        bool dump = false;
        if (argc == 6) {
            if (std::string(argv[5]) == "--dump") {
                dump = true;
            } else {
                throw std::invalid_argument("Unknown flag: " + std::string(argv[5]));
            }
        }

        std::ifstream in(ops_file);
        if (!in) {
            throw std::runtime_error("Failed to open ops file: " + ops_file);
        }

        std::vector<pageforge::Access> trace;
        std::string struct_line;

        if (index_type == "hash") {
            pageforge::ExtendibleHashIndex idx;
            std::string line;
            while (std::getline(in, line)) {
                size_t start = line.find_first_not_of(" \t\r\n");
                if (start == std::string::npos || line[start] == '#') {
                    continue;
                }
                std::istringstream iss(line.substr(start));
                char op = 0;
                int64_t key = 0;
                if (!(iss >> op >> key)) {
                    throw std::runtime_error("Malformed hash op line: " + line);
                }
                if (op == 'I') {
                    idx.Insert(key, trace);
                } else if (op == 'G') {
                    idx.Get(key, trace);
                } else if (op == 'D') {
                    idx.Delete(key, trace);
                } else {
                    throw std::runtime_error("Unsupported hash op: " + line);
                }
            }
            struct_line = idx.FormatStats();
        } else if (index_type == "btree") {
            pageforge::BPlusTreeIndex idx;
            std::string line;
            while (std::getline(in, line)) {
                size_t start = line.find_first_not_of(" \t\r\n");
                if (start == std::string::npos || line[start] == '#') {
                    continue;
                }
                std::istringstream iss(line.substr(start));
                char op = 0;
                if (!(iss >> op)) {
                    throw std::runtime_error("Malformed btree op line: " + line);
                }
                if (op == 'I') {
                    int64_t key = 0;
                    if (!(iss >> key)) throw std::runtime_error("Bad I op: " + line);
                    idx.Insert(key, trace);
                } else if (op == 'G') {
                    int64_t key = 0;
                    if (!(iss >> key)) throw std::runtime_error("Bad G op: " + line);
                    idx.Get(key, trace);
                } else if (op == 'D') {
                    int64_t key = 0;
                    if (!(iss >> key)) throw std::runtime_error("Bad D op: " + line);
                    idx.Delete(key, trace);
                } else if (op == 'S') {
                    int64_t lo = 0, hi = 0;
                    if (!(iss >> lo >> hi)) throw std::runtime_error("Bad S op: " + line);
                    idx.RangeScan(lo, hi, trace);
                } else {
                    throw std::runtime_error("Unsupported btree op: " + line);
                }
            }
            struct_line = idx.FormatStats();
        } else {
            throw std::invalid_argument("Unknown index type: " + index_type);
        }

        if (dump) {
            for (const auto& a : trace) {
                std::cout << a.page << ' ' << a.op << '\n';
            }
        }

        auto policy = pageforge::CreatePolicy(policy_name, frames);
        pageforge::BufferPool pool(frames, std::move(policy));
        for (const auto& a : trace) {
            pool.ProcessAccess(a.page, a.op);
        }

        std::cout << struct_line << '\n';
        std::cout << pageforge::FormatStatsLine(policy_name, frames, pool.stats()) << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}
