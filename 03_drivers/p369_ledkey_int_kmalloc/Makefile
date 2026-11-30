APP = ledkey_int_kmalloc_app
MOD = ledkey_int_kmalloc_dev_pkg
obj = $(APP).o
obj-m += $(MOD).o
$(MOD)-objs = ledkey_int_kmalloc_dev.o ledkey_mod.o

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

clean:app_clean
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- clean
app_clean:
	rm -rf $(APP)
