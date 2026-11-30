#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>

#define DHT11_DEV "/dev/dht11"

int main(int argc, char *argv[])
{
	char buf[64];
	int fd, n;
	int period = (argc > 1) ? atoi(argv[1]) : 2;

	while (1) {
		fd = open(DHT11_DEV, O_RDONLY);
		if (fd < 0) {
			perror("open " DHT11_DEV);
			return EXIT_FAILURE;
		}
		n = read(fd, buf, sizeof(buf) - 1);
		close(fd);
		if (n < 0) {
			perror("read");
			return EXIT_FAILURE;
		}
		buf[n] = '\0';
		printf("%s", buf);
		fflush(stdout);
		if (period <= 0)
			break;
		sleep(period);
	}
	return EXIT_SUCCESS;
}
