ifneq ($(KERNELRELEASE),)

obj-m := memstat.o

else

KDIR ?= /lib/modules/$(shell uname -r)/build
CC ?= gcc

.PHONY: all module clean

all: module memtest

module:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" modules

memtest: memtest.c
	$(CC) -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -o $@ $<

clean:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean
	$(RM) memtest

endif
