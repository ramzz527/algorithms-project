CXX ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra

bench: src/bench.cpp src/structures.hpp
	$(CXX) $(CXXFLAGS) -o $@ src/bench.cpp

benchmem: src/bench.cpp src/memcount.cpp src/structures.hpp
	$(CXX) $(CXXFLAGS) -o $@ src/bench.cpp src/memcount.cpp

data:
	python3 scripts/gen_data.py

run: bench
	mkdir -p results
	./bench data/generated results

plots:
	python3 scripts/plot.py

all: data run plots

clean:
	rm -f bench benchmem edgetest variantbench variantmem cachebench

.PHONY: data run plots all clean test

variantbench: src/variantbench.cpp src/structures.hpp src/variants.hpp
	$(CXX) $(CXXFLAGS) -o $@ src/variantbench.cpp

variantmem: src/variantbench.cpp src/memcount.cpp src/structures.hpp src/variants.hpp
	$(CXX) $(CXXFLAGS) -o $@ src/variantbench.cpp src/memcount.cpp

# 엣지 케이스 테스트 (AddressSanitizer·UBSan으로 메모리 오류도 함께 검사)
edgetest: src/edgetest.cpp src/structures.hpp src/variants.hpp
	$(CXX) -O1 -g -std=c++17 -Wall -fsanitize=address,undefined -o $@ src/edgetest.cpp

test: edgetest
	./edgetest
