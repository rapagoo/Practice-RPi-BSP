#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
#include <poll.h>

#define NODE_NAME "/dev/fnd_dev"

int main(int argc, char * argv[]) 
{
	int fd;
	char buf[128];
	int data;
	int ret;
	int key_data;
	struct pollfd Events[2];

	if(access(NODE_NAME, F_OK)) {       /* 노드 파일이 존재하는지 검사 */
		system("insmod fnd_clock_dev.ko");      /* 드라이버 적재 */
	}
	fd = open(NODE_NAME, O_RDWR);
	if(fd < 0)
	{
		perror("open()");
		return 2;
	}

    memset(Events, 0, sizeof(Events));
    Events[0].fd = fileno(stdin);
    Events[0].events = POLLIN;
    Events[1].fd = fd;
    Events[1].events = POLLIN;

	printf("1:hour,min\n");
	printf("2:min,sec\n");
	printf("3:mon,day\n");
	printf("4:year\n");
	printf("q:quit\n");

    printf("Input data: ");
	while(1){
 		ret = poll(Events, 2, 2000);
		if(ret < 0)
        {
            perror("poll()");
            return 2;
        }
        else if(ret == 0)
        {
//		    printf("poll time out \n");
            continue;
        }

		if(Events[0].revents & POLLIN)
        {
			fgets(buf,sizeof(buf),stdin);
			if(memcmp(buf, "q", 1) == 0) {
				break;
			}
			data = atoi(buf);
			write(fd, &data, sizeof(data));
			printf("#### data = %d\n", data);
		}
		else if(Events[1].revents & POLLIN)
        {
            ret = read(fd, &key_data, sizeof(key_data));
            if(ret<0)
            {
                perror("read()");
                return 2;
            }
			printf("key : %d\n",key_data);
			if(key_data == 0x80)
                break;
		}

	}

	close(fd);

	system("rmmod fnd_clock_dev");         /* 드라이버 제거 */

	printf("#### Exit program.\n");

	exit(0);
}
