#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
 #include <string.h>

#define NODE_NAME "/dev/fnd_dev"

int main(int argc, char * argv[]) 
{
	int fd;
	char buf[128];
	int data;

	if(access(NODE_NAME, F_OK)) {       /* 노드 파일이 존재하는지 검사 */
		system("insmod fnd_clock_dev.ko");      /* 드라이버 적재 */
	}
	fd = open(NODE_NAME, O_WRONLY);
	if(fd < 0)
	{
		perror("open()");
		return 2;
	}
	printf("1:hour,min\n");
	printf("2:min,sec\n");
	printf("3:mon,day\n");
	printf("4:year\n");
	printf("q:quit\n");

	while(1){
		printf("Input data: ");
		fgets(buf,sizeof(buf),stdin);
		if(memcmp(buf, "q", 1) == 0) {
			break;
		}

		data = atoi(buf);
		write(fd, &data, sizeof(data));
		printf("#### data = %d\n", data);
	}

	close(fd);

	system("rmmod fnd_clock_dev");         /* 드라이버 제거 */

	printf("#### Exit program.\n");

	exit(0);
}
