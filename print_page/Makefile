CROSS_COMPILE ?= riscv64-unknown-linux-gnu-
ARCH ?= riscv
CC = $(CROSS_COMPILE)gcc

obj-m := phys_page_print.o
KDIR := /home/bao/Desktop/workspace/keystone/build-generic64/buildroot.build/build/linux-6.1.32
PWD := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) clean
