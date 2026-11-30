#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include "ledshift.h"

#define DEVICE_FILENAME  "/dev/ledkey"	// c 230 0

static void print_state(int dev)
{
	shift_state st;
	int i;

	if(ioctl(dev, SHIFT_GETSTATE, &st) < 0)
	{
		perror("ioctl(SHIFT_GETSTATE)");
		return;
	}
	for(i = 0; i < 8; i++)
		putchar((st.led & (0x01 << i)) ? 'O' : 'X');
	printf("  dir:%s timer_val:%lu %s count:%lu\n",
			st.dir == DIR_LEFT ? "LEFT " : "RIGHT", st.timer_val,
			st.paused ? "[PAUSE]" : "[RUN]  ", st.count);
}

int main(int argc, char *argv[])
{
	int dev;
	int ret;
	char buff;
	char inputStr[80];
	struct pollfd Events[2];

	if(argc != 2)
	{
		printf("Usage : %s [led_pattern(0x01~0xff)]\n", argv[0]);
		return 1;
	}

	dev = open(DEVICE_FILENAME, O_RDWR);	/* blocking open */
	if(dev < 0)
	{
		perror("open");
		return 2;
	}
	buff = (char)strtoul(argv[1], NULL, 16);
	write(dev, &buff, sizeof(buff));

	puts("key1:LEFT key2:RIGHT key3:faster key4:slower key5:pause key6:resume key8:quit");
	puts("stdin g:state x:reset q:quit");
	print_state(dev);

	memset(Events, 0, sizeof(Events));
	Events[0].fd = fileno(stdin);
	Events[0].events = POLLIN;
	Events[1].fd = dev;
	Events[1].events = POLLIN;

	while(1)
	{
		ret = poll(Events, 2, 3000);
		if(ret < 0)
		{
			perror("poll");
			break;
		}
		if(ret == 0)
		{
			print_state(dev);
			continue;
		}
		if(Events[0].revents & POLLIN)
		{
			if(fgets(inputStr, sizeof(inputStr), stdin) == NULL)
				break;
			if(inputStr[0] == 'q')
				break;
			if(inputStr[0] == 'x' && ioctl(dev, SHIFT_RESET) < 0)
				perror("ioctl(SHIFT_RESET)");
			print_state(dev);
		}
		if(Events[1].revents & POLLIN)
		{
			/* poll 이 POLLIN 을 줬으므로 blocking read 여도 바로 리턴되어야 함 */
			ret = read(dev, &buff, sizeof(buff));
			if(ret < 0)
			{
				perror("read");
				break;
			}
			if(buff == 0)		/* 디바운스로 걸러진 키 */
				continue;
			printf("key%d -> ", buff);
			print_state(dev);
			if(buff == 8)
				break;
		}
	}
	close(dev);
	return 0;
}
