#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#define DEVICE_FILENAME  "/dev/ledkey"
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#pragma GCC diagnostic ignored "-Wstringop-overread"
int main()
{
    int dev;
	char led;
	char buff;
	char buffPre=0;
    int ret;

	if(access(DEVICE_FILENAME,F_OK))
	{
		ret=mknod(DEVICE_FILENAME,S_IRWXU|S_IRWXG|S_IFCHR, (230<<8)|32);
		if(ret<0)
    	{
       		perror("mknod()");
       		return 1;
    	}
	}

    printf( "1) device file open\n"); 
  
    dev = open( DEVICE_FILENAME, O_RDWR|O_NDELAY );
	printf("dev : %d\n",dev);
    if( dev < 0 )
    {
		perror("open");
		return 1;
	}
	getchar();
    do {
        ret = read(dev, &buff, sizeof(buff));

        if( buff != buffPre )
        {
            buffPre = buff;
            if(buff == 0)  //스위치 뗄때
            {
                continue;
            }
            printf("key : %d\n",buff);
			led = 1 << buff-1;
            write(dev,&led,sizeof(led));
            if(buff==8)
                break;
        }
		usleep(100);
    }while(1);

	printf( "6) device file close\n");
	ret = close(dev);
	printf( "ret = %08X\n", ret );
    return 0;
}
