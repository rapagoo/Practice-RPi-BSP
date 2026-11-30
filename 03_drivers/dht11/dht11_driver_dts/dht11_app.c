#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>

int main() {
    int fd;
    char buf[100];

    printf("Opening /dev/dht11...\n");
    fd = open("/dev/dht11", O_RDONLY);
    if (fd < 0) {
        perror("Failed to open device");
        return 1;
    }

    int bytes = read(fd, buf, sizeof(buf) - 1);
    if (bytes > 0) {
        buf[bytes] = '\0';
        printf("Result: %s", buf);
    } else {
        printf("Read failed\n");
    }

    close(fd);
    return 0;
}
