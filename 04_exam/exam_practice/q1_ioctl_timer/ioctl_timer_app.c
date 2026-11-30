#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include "ioctl_timer.h"

#define DEVICE_FILENAME  "/dev/kerneltimer"  //c 230 0

static void print_state(timer_info *info)
{
	int i;
	printf("timer_val:%lu(%lums) running:%d led:%#04x  ",
			info->timer_val, info->timer_val * 10, info->running, info->led_val);
	for(i=0;i<8;i++)
		putchar((info->led_val & (0x01 << i)) ? 'O' : 'X');
	putchar('\n');
}

static void usage(void)
{
	puts("----------------------------------------");
	puts(" s        : timer start");
	puts(" p        : timer stop");
	puts(" t [val]  : timer value (jiffies, 100=1sec)");
	puts(" l [hex]  : led write   (ex: l 0f)");
	puts(" k        : key read");
	puts(" g        : get state");
	puts(" q        : quit");
	puts("----------------------------------------");
}

int main(int argc, char *argv[])
{
	int dev;
	int ret;
	char buff;
	char cmd[80];
	timer_info info;

	if(argc != 3)
	{
		printf("Usage : %s [led_val(0x00~0xff)] [timer_val(1~)]\n", argv[0]);
		return 1;
	}

	dev = open(DEVICE_FILENAME, O_RDWR);
	if(dev < 0)
	{
		perror("open");
		return 2;
	}

	buff = (char)strtoul(argv[1], NULL, 16);
	write(dev, &buff, sizeof(buff));

	memset(&info, 0, sizeof(info));
	info.timer_val = strtoul(argv[2], NULL, 10);
	ret = ioctl(dev, TIMER_VALUE, &info);
	if(ret < 0)
	{
		perror("ioctl(TIMER_VALUE)");
		return 3;
	}

	ret = ioctl(dev, TIMER_START);
	if(ret < 0)
	{
		perror("ioctl(TIMER_START)");
		return 3;
	}

	/* 잘못된 명령은 -EINVAL 이어야 함 */
	ret = ioctl(dev, _IO(TIMER_MAGIC, 99));
	printf("invalid cmd test -> ret:%d (%s)\n", ret, ret < 0 ? "OK" : "FAIL: -EINVAL 리턴해야 함");

	usage();
	while(1)
	{
		printf("cmd> ");
		fflush(stdout);
		if(fgets(cmd, sizeof(cmd), stdin) == NULL)
			break;
		switch(cmd[0])
		{
			case 's':
				ret = ioctl(dev, TIMER_START);
				break;
			case 'p':
				ret = ioctl(dev, TIMER_STOP);
				break;
			case 't':
				info.timer_val = strtoul(cmd + 1, NULL, 10);
				ret = ioctl(dev, TIMER_VALUE, &info);
				break;
			case 'l':
				buff = (char)strtoul(cmd + 1, NULL, 16);
				ret = write(dev, &buff, sizeof(buff));
				break;
			case 'k':
				ret = read(dev, &buff, sizeof(buff));
				printf("key raw : %#04x\n", (unsigned char)buff);
				break;
			case 'g':
				ret = 0;
				break;
			case 'q':
				goto out;
			default:
				usage();
				continue;
		}
		if(ret < 0)
			perror("ioctl/read/write");
		if(ioctl(dev, TIMER_GETSTATE, &info) < 0)
			perror("ioctl(TIMER_GETSTATE)");
		else
			print_state(&info);
	}
out:
	ioctl(dev, TIMER_STOP);
	close(dev);
	return 0;
}
