CXX = g++
CXXFLAGS = -std=c++17 -O3 -Wall -Wextra -Wpedantic -fopenmp
PYTHON = python3

.PHONY: all dados benchmark clean
all: build/knn

build/knn: src/knn.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

dados:
	$(PYTHON) scripts/preparar_dados.py

benchmark: all
	$(PYTHON) scripts/benchmark.py

clean:
	rm -f build/knn
