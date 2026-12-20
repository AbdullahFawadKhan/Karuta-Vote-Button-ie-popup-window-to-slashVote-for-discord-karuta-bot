CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wpedantic -Isrc
CORE_SRCS := src/policies.cpp src/buffer_pool.cpp src/extendible_hash.cpp src/bplus_tree.cpp

.PHONY: all asan clean

all: build/sim build/index_sim

build:
	mkdir -p build

build/sim: $(CORE_SRCS) src/sim_main.cpp | build
	$(CXX) $(CXXFLAGS) $^ -o $@

build/index_sim: $(CORE_SRCS) src/index_sim_main.cpp | build
	$(CXX) $(CXXFLAGS) $^ -o $@

asan: | build
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra -Wpedantic -Isrc $(CORE_SRCS) src/sim_main.cpp -o build/sim_asan
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra -Wpedantic -Isrc $(CORE_SRCS) src/index_sim_main.cpp -o build/index_sim_asan

clean:
	rm -rf build
