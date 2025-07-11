ARCH := arm64
CROSS_COMPILE = `pwd`/../toolchains/aarch64/bin/aarch64-linux-gnu-
CC = $(CROSS_COMPILE)gcc
CXX = $(CROSS_COMPILE)g++
CFLAGS = -static
CXXFLAGS = -static
EXTRA_CFLAGS = -g -O0
LINUX_DIR := `pwd`/../linux

obj-m += rw_cca_interface.o

all: example rw_cca_interface

example: example.c lib_rw_cca.o
	$(CC) example.c lib_rw_cca.o -o $@ $(CFLAGS)

lib_rw_cca.o: lib_rw_cca.c lib_rw_cca.h
	$(CC) -c lib_rw_cca.c -o $@ $(CFLAGS)

rw_cca_interface: rw_cca_interface.c
	make -C $(LINUX_DIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) modules

clean:
	make -C $(LINUX_DIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) clean
	rm -f example lib_rw_cca.o
