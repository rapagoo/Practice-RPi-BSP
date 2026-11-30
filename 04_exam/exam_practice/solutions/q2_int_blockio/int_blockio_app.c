#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>

#define DEVICE_FILENAME  "/dev/ledkey"	// c 230 0

int main(int argc, char *argv[])
{
	int dev;
	int ret;
	int flag;
	char key;
	unsigned char led = 0;
	int idle = 0;

	if(argc != 2 || (argv[1][0] != 'b' && argv[1][0] != 'n'))
	{
		printf("Usage : %s [b|n]   (b:blocking, n:non-blocking)\n", argv[0]);
		return 1;
	}

	flag = O_RDWR;
	if(argv[1][0] == 'n')
		flag |= O_NONBLOCK;

	dev = open(DEVICE_FILENAME, flag);
	if(dev < 0)
	{
		perror("open");
		return 2;
	}
	write(dev, &led, sizeof(led));
	printf("%s mode, key8 : exit\n", (flag & O_NONBLOCK) ? "NON-BLOCKING" : "BLOCKING");

	while(1)
	{
		ret = read(dev, &key, sizeof(key));
		if(ret < 0)
		{
			perror("read");
			break;
		}
		if(key == 0)		/* non-blocking 모드에서 눌린 키 없음 */
		{
			if(++idle % 10 == 0)
				printf("no key... (%d)\n", idle / 10);
			usleep(100000);
			continue;
		}
		if(key < 1 || 8 < key)
		{
			printf("FAIL : key 번호는 1~8 이어야 함 (got %d)\n", key);
			continue;
		}

		led = 1 << (key - 1);		/* 누른 키의 LED만 ON */
		write(dev, &led, sizeof(led));
		printf("key : %d -> led : %#04x\n", key, led);
		if(key == 8)
			break;
	}
	led = 0;
	write(dev, &led, sizeof(led));
	close(dev);
	return 0;
}
