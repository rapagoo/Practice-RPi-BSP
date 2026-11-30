APP = ledkey_app
MOD = ledkey_dev
SRC := $(APP).c
obj := $(APP).o
obj-m += $(MOD).o
$(MOD)-objs = ledkey_mmap_dev.o ledkey_mod.o

KDIR := /home/ubuntu/pi_bsp/kernel/linux
#KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)
NFSDIR = /mnt/nfs

CROSS = ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-

#KDIR := /lib/modules/$(shell uname -r)/build
#CC := gcc
KDIR := /home/ubuntu/pi_bsp/kernel/linux
CC := arm-linux-gnueabihf-gcc

APPLDFLAGS := -D_REENTRANT -pthread

default:$(APP)
	$(MAKE) -C $(KDIR) M=$(PWD) modules $(CROSS)
	cp $(MOD).ko $(NFSDIR)

$(APP):$(SRC)
	$(CC) -o $@ $(SRC) $(APPLDFLAGS)
	cp $(APP) $(NFSDIR)

clean:app_clean
	$(MAKE) -C $(KDIR) M=$(PWD) $(CROSS) clean

app_clean:
	rm -rf $(APP)

