#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
//	int ret = mknod("/dev/ledkey", S_IRWXU|S_IRWXG|S_IFCHR, (240<<8)|1);
	int ret = mknod("/dev/ledkey", S_IRWXU|S_IRGRP|S_IFCHR, (240<<8)|1);
	if(ret < 0)
	{
		perror("mknod()");
	}
	return 0;
}
