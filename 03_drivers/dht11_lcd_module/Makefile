APP := dht11_app
MOD := dht11_lcd_dev
SRC := $(APP).c
obj-m := $(MOD).o
PWD := $(shell pwd)
CROSS = ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-

KDIR := /home/ubuntu/pi_bsp/kernel/linux
CC := arm-linux-gnueabihf-gcc
TEXTLCD_DIR := $(PWD)/../textlcd_module

APPLDFLAGS := -D_REENTRANT -pthread

default:$(APP) textlcd
	$(MAKE) -C $(KDIR) M=$(PWD) modules $(CROSS) KBUILD_EXTRA_SYMBOLS=$(TEXTLCD_DIR)/Module.symvers
	cp $(MOD).ko /srv/nfs

textlcd:
	$(MAKE) -C $(KDIR) M=$(TEXTLCD_DIR) modules $(CROSS)
	cp $(TEXTLCD_DIR)/textlcd_dev.ko /srv/nfs

$(APP):$(SRC)
	$(CC) -o $@ $< $(APPLDFLAGS)
	cp $(APP) /srv/nfs

clean:app_clean
	$(MAKE) -C $(KDIR) M=$(PWD) $(CROSS) clean

app_clean:
	rm -rf $(APP)

.PHONY: default textlcd clean app_clean
