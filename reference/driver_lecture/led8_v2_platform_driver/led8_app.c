#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>

#define LED_DEV_PATH "/dev/multi_led"

int main(int argc, char *argv[])
{
    int fd;
    unsigned char val;
    unsigned char read_val;

    if (argc < 2) {
        printf("Usage: %s <hex_value or 0x00-0xff>\n", argv[0]);
        return 1;
    }

    // 인자값을 8비트 정수(0~255)로 변환
    val = (unsigned char)strtol(argv[1], NULL, 16);

    fd = open(LED_DEV_PATH, O_RDWR);
    if (fd < 0) {
        perror("Failed to open LED device");
        return 1;
    }

    // 1바이트 값을 드라이버로 전달
    if (write(fd, &val, 1) < 0) {
        perror("Failed to write LED value");
        close(fd);
        return 1;
    }
    printf("Successfully sent 0x%02X to %s\n", val, LED_DEV_PATH);

    // 현재 LED 상태 확인 (Read)
    if (read(fd, &read_val, 1) == 1) {
        printf("Read back status from driver: 0x%02X\n", read_val);
    }

    close(fd);
    return 0;
}
