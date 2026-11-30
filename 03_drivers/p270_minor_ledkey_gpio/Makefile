APP = minor_app
MOD = minor_dev
obj = $(APP).o
obj-m += $(MOD).o

KDIR := /home/ubuntu/pi_bsp/kernel/linux
#KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)
NFSDIR = /srv/nfs

default:$(obj)
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- modules
	cp $(MOD).ko $(NFSDIR)

%.o:%.c
	arm-linux-gnueabihf-gcc -o $(APP) $<
	cp $(APP) $(NFSDIR)

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- clean
