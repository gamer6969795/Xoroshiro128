CXX      ?= g++
ARCH     ?= sm_89

NVCC     := $(shell command -v nvcc 2>/dev/null)
CLANG    := $(shell command -v clang++ 2>/dev/null)

.PHONY: all test test-full clean

all: xsetseed_kernel.ptx xsetseed_solve

xsetseed_kernel.ptx: xsetseed_kernel.cu layout.hpp
ifneq ($(NVCC),)
	$(NVCC) -O3 -std=c++17 -arch=$(ARCH) -Xptxas -v -ptx $< -o $@
else ifneq ($(CLANG),)
	$(CLANG) -x cuda --cuda-gpu-arch=$(ARCH) --cuda-device-only -nocudalib -nocudainc -O3 -std=c++17 -S $< -o $@
else
	$(error Neither nvcc nor clang++ found in PATH)
endif

xsetseed_solve: xsetseed_solver.cpp cuda_driver.hpp layout.hpp
	$(CXX) -O3 -std=c++17 -Wall -Wextra -fopenmp xsetseed_solver.cpp -ldl -o $@

test: all
	python3 verify_xsetseed.py ./xsetseed_solve --quick

test-full: all
	python3 verify_xsetseed.py ./xsetseed_solve

clean:
	rm -f xsetseed_solve xsetseed_kernel.ptx xsetseed_kernel.cubin *.cubin *.o

# T4 / 64 KB-shared-memory GPUs (sm_75): folded 2^17-bit filter, exact bitmap in global memory.
# Builds a cubin (avoids PTX JIT version errors when nvcc is newer than the driver).
t4:
	nvcc -O3 -std=c++17 -arch=sm_75 -cubin xsetseed_kernel_t4.cu -o xsetseed_kernel.cubin
	$(CXX) -O3 -std=c++17 -Wall -Wextra -fopenmp -DT4 xsetseed_solver.cpp -ldl -o xsetseed_solve

test-t4: t4
	python3 verify_xsetseed.py ./xsetseed_solve --quick
