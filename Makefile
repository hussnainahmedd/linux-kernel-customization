obj-m += schedinfo.o
KDIR ?= $(HOME)/linux-6.12.121

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
