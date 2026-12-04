CXX ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra

bench: src/bench.cpp src/memcount.cpp src/structures.hpp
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
	rm -f bench

.PHONY: data run plots all clean
