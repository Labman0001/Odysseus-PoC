# Cross-compilation toolchain prefix.
CROSS_COMPILE ?= riscv64-unknown-linux-gnu-
# Target architecture.
ARCH ?= riscv

# Kernel modules to build (one .o per .c file).
obj-m := trace_mem.o close_hart.o modify_data.o

# Kernel source tree (the keystone buildroot Linux tree).
KDIR ?= /path/to/your/keystone/buildroot.build/build/linux-6.1.32
PWD := $(shell pwd)
# Output directory for the built .ko files.
KO_DIR := ko_output

# Default target: build modules, collect the .ko files, then clean intermediates.
all:
	# Step 1: compile the kernel modules.
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) modules
	# Step 2: create the output directory (ignore if it already exists).
	mkdir -p $(KO_DIR)
	# Step 3: move the .ko files into the output directory.
	mv -f *.ko $(KO_DIR)/
	# Step 4: remove intermediate build files.
	rm -rf *.o *.mod *.mod.c *.mod.o *.symvers modules.order Module.symvers .tmp_versions *.ko.unsigned .*.cmd

# Clean target: remove kernel build artifacts and the output directory.
clean:
	# Clean the kernel module build files.
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) clean
	# Remove the output directory and its contents.
	rm -rf $(KO_DIR)
	# Remove any residual .mod files.
	rm -rf *.mod

.PHONY: all clean
