CXX ?= g++
CXXFLAGS ?= -O3 -std=c++17 -march=native
PTHREAD_FLAGS ?= -pthread
OPENMP_FLAGS ?= -fopenmp

TARGETS = gen_data gauss_serial gauss_pthread gauss_openmp

all: $(TARGETS)

gen_data: gen_data.cpp gauss_common.h
	$(CXX) $(CXXFLAGS) -o $@ gen_data.cpp

gauss_serial: gauss_serial.cpp gauss_common.h simd_utils.h
	$(CXX) $(CXXFLAGS) -o $@ gauss_serial.cpp

gauss_pthread: gauss_pthread.cpp gauss_common.h simd_utils.h
	$(CXX) $(CXXFLAGS) $(PTHREAD_FLAGS) -o $@ gauss_pthread.cpp

gauss_openmp: gauss_openmp.cpp gauss_common.h simd_utils.h
	$(CXX) $(CXXFLAGS) $(OPENMP_FLAGS) -o $@ gauss_openmp.cpp

clean:
	rm -f $(TARGETS) *.o *.dat

.PHONY: all clean
