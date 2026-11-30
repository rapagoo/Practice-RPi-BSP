#include <stdio.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/select.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <poll.h>
#include <string.h>


#define BUF_SIZE 30
#define DEVICE_FILENAME "/dev/ledkey"

int main(int argc, char *argv[])
{
	fd_set reads, temps;
	int result, str_len;

	struct timeval timeout;
	int dev;
    char buff;
    int ret;
    int num = 1;
    struct pollfd Events[2];
    char keyStr[80];


	if(argc != 2)
    {
        printf("Usage : %s [led_data(0x00~0xff)]\n",argv[0]);
        return 1;
    }
    buff = (char)strtoul(argv[1],NULL,16);
    if((buff < 0x00) || (0xff < buff))
    {
        printf("Usage : %s [led_data(0x00~0xff)]\n",argv[0]);
        return 2;
    }

//  dev = open(DEVICE_FILENAME, O_RDWR | O_NONBLOCK);
    dev = open(DEVICE_FILENAME, O_RDWR );
    if(dev < 0)
    {
        perror("open");
        return 2;
    }
    write(dev,&buff,sizeof(buff));


	FD_ZERO(&reads);
	FD_SET(0, &reads); // 0 is standard input(console)
	FD_SET(dev, &reads); //keyled

	while(1)
	{
		temps=reads;
		timeout.tv_sec=2;
		timeout.tv_usec=0;
		result=select(dev+1, &temps, 0, 0, &timeout);

		if(result==-1)
		{
			puts("select() error!");
			break;
		}
		else if(result==0)
		{
			printf("poll time out : %d Sec\n",2*num++);
            continue;
		}
		else 
		{
			if(FD_ISSET(0, &temps)) 
			{
				fgets(keyStr,sizeof(keyStr),stdin);
				//          if(keyStr[0] == 'q')
				if(!strcmp(keyStr, "q\n"))
					break;
				keyStr[strlen(keyStr)-1] = '\0';  //'\n' clear
				printf("STDIN : %s\n",keyStr);
				buff = (char)atoi(keyStr);
				if(buff != 0)
					buff = 1 << buff-1;
				write(dev,&buff,sizeof(buff));
				if(buff == 0x80)
					break;
			}
			else if(FD_ISSET(dev, &temps))
			{
				ret = read(dev,&buff,sizeof(buff));
            	printf("key_no : %d\n",buff);
            	if(buff == 8)
                	break;
            	buff = 1 << buff-1;
            	write(dev,&buff,sizeof(buff));
			}
		}
	}
	return 0;
}
