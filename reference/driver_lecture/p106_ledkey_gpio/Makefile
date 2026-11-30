MOD = hello_ledkey_gpio
obj-m += $(MOD).o

KDIR := /home/ubuntu/pi_bsp/kernel/linux
#KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

default:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- modules
	cp $(MOD).ko /srv/nfs

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- clean
