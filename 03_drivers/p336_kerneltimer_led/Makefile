#APP = kerneltimer_app
MOD = kerneltimer_dev_pkg
#obj = $(APP).o
obj-m += $(MOD).o
$(MOD)-objs = kerneltimer_dev.o ledkey_mod.o

KDIR := /home/ubuntu/pi_bsp/kernel/linux
#KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

#default:$(obj)
default:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- modules
	cp $(MOD).ko /srv/nfs_pi

%.o:%.c
	arm-linux-gnueabihf-gcc -o $(APP) $<
	cp $(APP) /srv/nfs_pi

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- clean
