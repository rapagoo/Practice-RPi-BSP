APP = ledkey_app
MOD = ledkey_driver
SRC := $(APP).c
obj-m := $(MOD).o
PWD := $(shell pwd)
CROSS = ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-

#KDIR := /lib/modules/$(shell uname -r)/build
#CC := gcc
KDIR := /home/ubuntu/pi_bsp/kernel/linux
CC := arm-linux-gnueabihf-gcc

APPLDFLAGS := -D_REENTRANT -pthread
NFSDIR = /srv/nfs

default:$(APP)
	$(MAKE) -C $(KDIR) M=$(PWD) modules $(CROSS)
	cp $(MOD).ko $(NFSDIR)

$(APP):$(SRC)
	$(CC) -o $@ $< $(APPLDFLAGS)
	cp $(APP) $(NFSDIR)

clean:app_clean
	$(MAKE) -C $(KDIR) M=$(PWD) $(CROSS) clean

app_clean:
	rm -rf $(APP)

