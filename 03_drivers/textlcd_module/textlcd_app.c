#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define LCD1_DEBUGFS_PATH "/sys/kernel/debug/textlcd_line_0"
#define LCD2_DEBUGFS_PATH "/sys/kernel/debug/textlcd_line_1"
#define MAX_BUFFER 64

int main(int argc, char *argv[]) {
    FILE *fp1;
    FILE *fp2;

    // 1. 인자(Argument) 개수 체크
    if (argc < 2) {
        fprintf(stderr, "사용법: %s \"출력할 문자열\"\n", argv[0]);
        fprintf(stderr, "예시  : %s \"Hello, LCD!\"\n", argv[0]);
        return EXIT_FAILURE;
    }

    // 2. root 권한 체크 (debugfs 접근용)
    if (getuid() != 0) {
        fprintf(stderr, "에러: 이 프로그램은 root 권한이 필요합니다. 'sudo'를 사용해 주세요.\n");
        return EXIT_FAILURE;
    }

    // 3. debugfs 파일 열기 (쓰기 모드)
    fp1 = fopen(LCD1_DEBUGFS_PATH, "w");
    if (fp1 == NULL) {
        perror("에러: LCD 디바이스 파일을 열 수 없습니다");
        fprintf(stderr, "드라이버가 로드되었는지, 경로(%s)가 맞는지 확인하세요.\n", LCD1_DEBUGFS_PATH);
        return EXIT_FAILURE;
    }
    // 3. debugfs 파일 열기 (쓰기 모드)
    fp2 = fopen(LCD2_DEBUGFS_PATH, "w");
    if (fp2 == NULL) {
        perror("에러: LCD 디바이스 파일을 열 수 없습니다");
        fprintf(stderr, "드라이버가 로드되었는지, 경로(%s)가 맞는지 확인하세요.\n", LCD2_DEBUGFS_PATH);
        return EXIT_FAILURE;
    }

    // 4. 입력받은 문자열을 파일에 쓰기
    // argv[1]의 내용을 LCD 노드에 기록합니다.
    if (fprintf(fp1, "%s", argv[1]) < 0) {
        perror("에러: LCD에 데이터를 쓰는 도중 오류가 발생했습니다");
        fclose(fp1);
        return EXIT_FAILURE;
    }
    printf("성공: LCD 라인 0에 \"%s\"을(를) 전송했습니다.\n", argv[1]);

    // 4. 입력받은 문자열을 파일에 쓰기
    // argv[1]의 내용을 LCD 노드에 기록합니다.
    if (fprintf(fp2, "%s", argv[2]) < 0) {
        perror("에러: LCD에 데이터를 쓰는 도중 오류가 발생했습니다");
        fclose(fp2);
        return EXIT_FAILURE;
    }
    printf("성공: LCD 라인 1에 \"%s\"을(를) 전송했습니다.\n", argv[2]);

    // 5. 버퍼 비우기 및 파일 닫기 (이 시점에 드raw버의 write 콜백이 호출됨)
//    fflush(fp1);
    fclose(fp1);

//    fflush(fp2);
    fclose(fp2);

    return EXIT_SUCCESS;
}
