# Cross-compilation toolchain (default value)
CROSS_COMPILE ?= riscv64-unknown-linux-gnu-
# Architecture (default value)
ARCH ?= riscv
# Compiler (reuse cross-compilation prefix)
CC = $(CROSS_COMPILE)gcc

# Specify multiple independent modules (each .o corresponds to a .c file)
obj-m := trace_mem.o close_hart.o modify_data.o

# Kernel source code directory (keep your original path)
KDIR := /home/bao/Desktop/workspace/keystone/build-generic64/buildroot.build/build/linux-6.1.32
# Current directory path
PWD := $(shell pwd)
# Directory to store final .ko files (customizable)
KO_DIR := ko_output

# Build target: compile modules → create ko directory → move ko files → clean intermediate files
all:
	# Step 1: Compile kernel modules (original logic)
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) modules
	# Step 2: Create ko output directory (ignore if exists)
	mkdir -p $(KO_DIR)
	# Step 3: Move all .ko files to the output directory
	mv -f *.ko $(KO_DIR)/
	# Step 4: Delete intermediate files (including .mod files)
	rm -rf *.o *.mod *.mod.c *.mod.o *.symvers modules.order Module.symvers .tmp_versions *.ko.unsigned .*.cmd

# Clean target: clean kernel build artifacts + ko output directory
clean:
	# Clean kernel module build files
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) clean
	# Delete ko output directory and its contents
	rm -rf $(KO_DIR)
	# Ensure residual .mod files are deleted (double insurance)
	rm -rf *.mod