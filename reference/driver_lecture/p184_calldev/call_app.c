#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#define DEVICE_FILENAME  "/dev/calldev"
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#pragma GCC diagnostic ignored "-Wstringop-overread"
int main()
{
    int dev;
    char buff[128];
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
	printf( "2) seek function call\n");
	ret = lseek( dev, 0x20, SEEK_SET );
	printf( "ret = %#010x\n", ret );

	printf( "3) read function call\n");
	ret = read(dev,(char *)0x30, 0x31 );              
	printf( "ret = %08X\n", ret );

	printf( "4) write function call\n");
	ret = write(dev,(char *)0x40,0x41 );
	printf( "ret = %08X\n", ret );

	printf( "5) ioctl function call\n");
	ret = ioctl(dev, 0x51, 0x52 );
	printf( "ret = %08X\n", ret );

	printf( "6) device file close\n");
	ret = close(dev);
	printf( "ret = %08X\n", ret );
    return 0;
}
