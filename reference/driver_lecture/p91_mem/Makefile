APP = mem_led

default:
	arm-linux-gnueabihf-gcc -o $(APP) $(APP).c
	cp $(APP) /srv/nfs_pi

clean:
	rm -rf $(APP) $(APP).o
