#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>

#define DEVICE_PATH "/dev/dht11"

int main() {
    int fd;
    char buffer[64];

    fd = open(DEVICE_PATH, O_RDONLY);
    if (fd < 0) {
        perror("Failed to open device file. Did you create /dev/dht11 and load the module?");
        return 1;
    }

    printf("Reading from DHT11 sensor...\n");

    // 드라이버의 read 함수 호출
    ssize_t ret = read(fd, buffer, sizeof(buffer));
    if (ret < 0) {
        perror("Failed to read data from sensor (Check wiring or try again)");
        close(fd);
        return 1;
    }

    printf("Result -> %s", buffer);

    close(fd);
    return 0;
}
