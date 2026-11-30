APP = dht11_app
MOD = dht11_dev
obj = $(APP).o
obj-m += $(MOD).o

KDIR := /home/ubuntu/pi_bsp/kernel/linux
#KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

default:$(obj)
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- modules
	cp $(MOD).ko /srv/nfs_pi

%.o:%.c
	arm-linux-gnueabihf-gcc -o $(APP) $<
	cp $(APP) /srv/nfs_pi

clean:app_clean
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- clean

app_clean:
	rm -rf $(APP)
