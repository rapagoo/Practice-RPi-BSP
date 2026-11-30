#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include "kerneltimer_ioctl.h"

#define DEVICE_FILENAME  "/dev/ledkey"	// c 230 0

int main(int argc, char *argv[])
{
	int dev;
	int ret;
	char buff;
	char inputStr[80];
	int timeoutCnt = 0;
	keyled_data info;
	struct pollfd Events[2];

	if(argc != 3)
	{
		printf("Usage : %s [led_val(0x00~0xff)] [timer_val(1/100sec)]\n", argv[0]);
		return 1;
	}

	dev = open(DEVICE_FILENAME, O_RDWR | O_NONBLOCK);
	if(dev < 0)
	{
		perror("open");
		return 2;
	}

	buff = (char)strtoul(argv[1], NULL, 16);
	write(dev, &buff, sizeof(buff));

	info.timer_val = strtoul(argv[2], NULL, 10);
	if(ioctl(dev, TIMER_VALUE, &info) < 0)
		perror("ioctl(TIMER_VALUE)");
	if(ioctl(dev, TIMER_START) < 0)
		perror("ioctl(TIMER_START)");

	puts("stdin  : [숫자] timer_val 변경, s:stop, r:restart, q:quit");
	puts("ledkey : key1~7 -> led 패턴 변경, key8 -> quit");

	memset(Events, 0, sizeof(Events));
	Events[0].fd = fileno(stdin);
	Events[0].events = POLLIN;
	Events[1].fd = dev;
	Events[1].events = POLLIN;

	while(1)
	{
		ret = poll(Events, 2, 2000);
		if(ret < 0)
		{
			perror("poll");
			break;
		}
		else if(ret == 0)
		{
			printf("poll time out : %d sec\n", 2 * ++timeoutCnt);
			continue;
		}

		if(Events[0].revents & POLLIN)		// stdin
		{
			if(fgets(inputStr, sizeof(inputStr), stdin) == NULL)
				break;
			inputStr[strcspn(inputStr, "\n")] = '\0';
			if(!strcmp(inputStr, "q"))
				break;
			else if(!strcmp(inputStr, "s"))
				ret = ioctl(dev, TIMER_STOP);
			else if(!strcmp(inputStr, "r"))
				ret = ioctl(dev, TIMER_START);
			else
			{
				info.timer_val = strtoul(inputStr, NULL, 10);
				ret = ioctl(dev, TIMER_VALUE, &info);
				if(ret == 0)
					printf("timer_val : %lu\n", info.timer_val);
			}
			if(ret < 0)
				perror("ioctl");
		}
		if(Events[1].revents & POLLIN)		// ledkey
		{
			ret = read(dev, &buff, sizeof(buff));
			if(ret < 0)
			{
				perror("read");
				break;
			}
			printf("key_no : %d\n", buff);
			if(buff == 0)
			{
				puts("FAIL : POLLIN 인데 key가 0 (poll 구현 확인)");
				continue;
			}
			if(buff == 8)
				break;
			buff = 1 << (buff - 1);
			write(dev, &buff, sizeof(buff));
		}
	}
	close(dev);		// release 에서 타이머 정지 + LED OFF 되어야 함
	return 0;
}
