#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>

#define LED_DEV_PATH "/dev/multi_ledkey"

int main(void)
{
    int fd;
    unsigned char current_val = 0x00;
    unsigned char prev_val = 0xFF; // 부팅 직후 첫 상태 감지를 위해 다르게 초기화

    fd = open(LED_DEV_PATH, O_RDWR);
    if (fd < 0) {
        perror("Failed to open device");
        return 1;
    }

    printf("Starting Key-to-LED monitoring loop (Press Ctrl+C to exit)...\n");

    while (1) {
        // 커널 드라이버로부터 현재 8개 키의 상태값을 읽음 (파일 오프셋 리셋을 위해 lseek 사용 가능하나 단순 구현 시 생략 혹은 lseek 처리)
        lseek(fd, 0, SEEK_SET);
        if (read(fd, &current_val, 1) < 0) {
            perror("Failed to read key status");
            usleep(100000);
            continue;
        }

        // 키 상태에 변화가 발생했을 때만 LED로 write 수행
        if (current_val != prev_val) {
            printf("Key status changed! Previous: 0x%02X -> Current: 0x%02X\n", prev_val, current_val);
            
            if (write(fd, &current_val, 1) < 0) {
                perror("Failed to write LED value");
            } else {
                printf("Successfully mirrored key state (0x%02X) to LEDs.\n", current_val);
            }

            prev_val = current_val;
        }

        // 과도한 CPU 점유율 방지를 위한 50ms 폴링 주기
        usleep(50000);
    }

    close(fd);
    return 0;
}
