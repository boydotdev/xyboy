# Browser linker subset; validate every final object, not only this smoke fixture.
BFIN_CC := $(CURDIR)/bin/bfin-elf-gcc
BFIN_CXX := $(CURDIR)/bin/bfin-elf-g++
BFIN_FLAGS := -mcpu=bf707 -mno-long-calls -O2 -fomit-frame-pointer -ffreestanding -fno-common -fno-pic -fno-pie -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-stack-protector -fno-function-sections -fno-data-sections -fno-jump-tables -fno-optimize-sibling-calls -fno-reorder-blocks-and-partition -fno-weak
WASM_CXX := $(CURDIR)/bin/wasm-clang++
WASM_FLAGS := --target=wasm32 -O2 -nostdlib -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics -Wl,--no-entry -Wl,--export-all
