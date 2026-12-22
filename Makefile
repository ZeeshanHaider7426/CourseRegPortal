CXX ?= g++
CPPFLAGS += -Iapp/common
CXXFLAGS ?= -std=c++17 -Wall -Wextra -O2 -pthread
COMMON = app/common/data.cpp app/common/fifo.cpp app/common/log.cpp
HEADERS = $(wildcard app/common/*.hpp)
.PHONY: all test clean run experiments
all: build/portal build/validation_worker build/allocator build/checker build/test_shared build/algorithms
build:
	mkdir -p build
build/portal: module1-249584/portal.cpp $(COMMON) $(HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(COMMON) -o $@
build/validation_worker: module1-249584/validation_worker.cpp $(COMMON) $(HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(COMMON) -o $@
build/allocator: module2-249625/seat-allocator/allocator.cpp $(COMMON) $(HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(COMMON) -o $@
build/checker: module2-249625/clash-checker/checker.cpp $(COMMON) $(HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(COMMON) -o $@
build/test_shared: tests/test_shared.cpp $(COMMON) $(HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(COMMON) -o $@
build/algorithms: module2-249625/algorithms/algorithms.cpp | build
	$(CXX) $(CXXFLAGS) $< -o $@
experiments: build/algorithms
	mkdir -p graphs
	./build/algorithms
	python3 module2-249625/algorithms/plot.py
run: all
	bash scripts/run.sh
test: all
	bash scripts/test_pipeline.sh
clean:
	rm -rf build
