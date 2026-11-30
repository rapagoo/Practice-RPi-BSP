APP = ioctl_ledkey_app
MOD = ioctl_ledkey_dev_pkg
obj = $(APP).o
obj-m += $(MOD).o
$(MOD)-objs = ioctl_ledkey_dev.o ledkey_mod.o

KDIR := /home/ubuntu/pi_bsp/kernel/linux
#KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)
NFSDIR = /srv/nfs_pi

default:$(obj)
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- modules
	cp $(MOD).ko $(NFSDIR)

%.o:%.c
	arm-linux-gnueabihf-gcc -o $(APP) $<
	cp $(APP) $(NFSDIR)

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- clean
