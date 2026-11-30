#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

// 예시: 접근하고자 하는 하드웨어의 물리 시작 주소 (예: 특정 GPIO 레지스터 베이스 주소)
#define TARGET_PHY_ADDR  0xfe200000 
#define MAP_SIZE         4096UL     // 매핑할 메모리 크기 (보통 페이지 단위인 4KB)

int main(int argc, char **argv) {
    int fd;
    void *map_base;
    volatile unsigned int *target_reg;
    unsigned int read_val;

    // 1. /dev/mem 파일 열기 (읽기/쓰기 및 동기화 모드)
    fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0) {
        perror("open /dev/mem failed (root 권한이 필요합니다)");
        return -1;
    }
    printf("/dev/mem opened successfully.\n");

    // 2. mmap을 이용해 물리 주소를 가상 주소 공간으로 매핑
    map_base = mmap(
        NULL,                    // 커널이 알아서 가상 주소 할당
        MAP_SIZE,                // 매핑할 크기
        PROT_READ | PROT_WRITE,  // 읽기 및 쓰기 권한 허용
        MAP_SHARED,              // 다른 프로세스와 공유 가능한 매핑
        fd,                      // /dev/mem 파일 디스크립터
        TARGET_PHY_ADDR          // 접근할 물리 메모리 주소
    );

    if (map_base == MAP_FAILED) {
        perror("mmap failed");
        close(fd);
        return -1;
    }
    printf("Physical address 0x%X mapped to virtual address %p\n", TARGET_PHY_ADDR, map_base);

    // 3. 특정 레지스터 주소 포인터 지정 (volatile 키워드 필수: 최적화 방지)
    target_reg = (volatile unsigned int *)map_base;

    // --- [읽기 테스트] ---
    read_val = *target_reg;
    printf("Register Value at 0x%X: 0x%08X\n", TARGET_PHY_ADDR, read_val);

    // --- [쓰기 테스트 - 필요시 주석 해제] ---
    // *target_reg = 0x12345678; // 레지스터에 직접 값 쓰기
    // printf("Wrote value to register.\n");

    // 4. 자원 해제 및 정리
    if (munmap(map_base, MAP_SIZE) < 0) {
        perror("munmap failed");
    }
    
    close(fd);
    return 0;
}
