obj-m += test_set_memory.o
all:
	make -C /lib/modules/$(shell uname -r)/build M=$(PWD) modules
