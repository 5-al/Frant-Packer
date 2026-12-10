CXX ?= g++
SRC_DIR := src

# --- Base flags -----------------------------------------------------------
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra

# --- Security hardening ---------------------------------------------------
# Compile-time mitigations:
#   -fstack-protector-strong  stack canaries on at-risk functions
#   -D_FORTIFY_SOURCE=2       bounds-checked libc calls (needs -O1+)
#   -Wformat -Wformat-security  catch unsafe format strings at build time
#   -fcf-protection=full      Intel CET (shadow stack + IBT); no-op on
#                             CPUs without CET, harmless to keep
# Static runtime linking removes the libstdc++/libgcc/libwinpthread DLL
# dependencies, eliminating the DLL-search-order hijacking surface.
SECFLAGS := -fstack-protector-strong -D_FORTIFY_SOURCE=2 \
            -Wformat -Wformat-security -fcf-protection=full \
            -static -static-libgcc -static-libstdc++

# Link-time PE mitigations (verified set for MinGW-w64 ld):
#   --dynamicbase      ASLR
#   --high-entropy-va  64-bit high-entropy ASLR
#   --nxcompat         DEP / NX
# -s strips the symbol table to reduce information leakage.
# Note: Control Flow Guard (--guard-cf) is not supported by MinGW's linker.
LDFLAGS ?= -Wl,--dynamicbase -Wl,--high-entropy-va -Wl,--nxcompat -s

.PHONY: all clean run
all: $(SRC_DIR)/packer.exe $(SRC_DIR)/packer-rerun.exe

$(SRC_DIR)/packer.exe: $(SRC_DIR)/packer.cpp
	$(CXX) $(CXXFLAGS) $(SECFLAGS) "$<" -o "$@" $(LDFLAGS)

$(SRC_DIR)/packer-rerun.exe: $(SRC_DIR)/packer-rerun.cpp
	$(CXX) $(CXXFLAGS) $(SECFLAGS) "$<" -o "$@" $(LDFLAGS)

run: all
	python main.py

clean:
	-del /Q $(SRC_DIR)\packer.exe $(SRC_DIR)\packer-rerun.exe 2>NUL || rm -f $(SRC_DIR)/packer.exe $(SRC_DIR)/packer-rerun.exe
