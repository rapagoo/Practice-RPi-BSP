# Practice-RPi-BSP

온디바이스AI SW개발 과정의 **Raspberry Pi 4 임베디드 리눅스 BSP·디바이스 드라이버 실습 코드**입니다. (2026.10 ~ 11)

U-Boot와 커널 소스를 직접 고쳐 빌드하고, LED·스위치 모듈을 제어하는 디바이스 드라이버를 단계별로 만들었습니다. 마지막에는 Yocto로 직접 만든 레이어를 넣은 이미지를 빌드했습니다.

- 보드: Raspberry Pi 4 (BCM2711, 32비트 ARM으로 빌드)
- 호스트: VirtualBox Ubuntu, `arm-linux-gnueabihf-` 크로스 컴파일, NFS로 모듈·앱 전달
- 커널: raspberrypi/linux `rpi-6.12.y`
- 주변장치: 8 LED 모듈, 8 스위치 모듈, 4자리 FND, Text LCD, DHT11

> KCCI 수업 교재와 실습을 따라 작성한 코드가 바탕입니다. 커널·U-Boot·poky 원본 소스는 넣지 않고, **바꾼 부분은 패치 파일로, 새로 만든 파일은 그대로** 넣었습니다. 드라이버 폴더 이름의 `pNNN`은 교재 쪽 번호입니다. 강사가 배포한 강의 코드는 비교해 보며 공부하려고 `reference/`에 따로 두었습니다.

## 실습 목록

| 단계 | 주제 | 핵심 내용 | 폴더 |
|---|---|---|---|
| 01 | U-Boot | `start.S`에 어셈블리로 GPIO 레지스터를 직접 써서 부팅 직후 LED 시프트, key7 입력 시 탈출. U-Boot 명령 `led [0x00~0xff]` 추가 (LED 출력, 키 입력 표시, key7로 종료) | [01_uboot](01_uboot) |
| 02 | 커널 | 시스템 콜 463번 `sys_mysyscall` 추가, LED·key 드라이버를 커널 트리(`drivers/char/kcci_ledkey`)에 Kconfig 메뉴로 넣어 커널과 함께 모듈로 빌드(`CONFIG_KCCI_LEDKEY=m`), 부팅 로고 교체, 전용 defconfig | [02_kernel](02_kernel) |
| 03 | 디바이스 드라이버 | 모듈 기초 → 문자 디바이스 → ioctl → 커널 타이머 → 인터럽트 → blocking I/O → poll → proc → mmap → 플랫폼 드라이버·DT 오버레이 | [03_drivers](03_drivers) |
| 04 | 평가 대비 | 평가 과제 풀이, 범위별 연습문제 4개를 직접 만들어 풀기 | [04_exam](04_exam) |
| 05 | Yocto | `meta-rpilinux` 레이어: 커스텀 이미지 레시피, 앱 파일 설치 레시피, `pi` 계정 생성 | [05_yocto](05_yocto) |

### 03 디바이스 드라이버 세부

| 주제 | 폴더 |
|---|---|
| `/dev/mem` + `mmap`으로 사용자 공간에서 GPIO 제어 | `p87_mknod`, `p91_mem` |
| 모듈 기초, 모듈 파라미터 | `p106_*`, `p112_*` |
| 문자 디바이스 `file_operations`, read/write, 부번호 | `p184_calldev`, `p238_*`, `p270_minor_ledkey_gpio` |
| ioctl | `p302_ioctl_ledkey` |
| 커널 타이머 | `p336_*` |
| 인터럽트, `kmalloc` | `p369_*` |
| blocking I/O (wait queue), poll | `p399_ledkey_blockio`, `p432_*` |
| proc 파일시스템, mmap, 단일 프로세스 열기 제한 | `p530_ledkey_proc`, `p584_ledkey_mmap`, `p611_ledkey_single_process` |
| 응용 장치 | `fnd*` (4자리 FND 시계), `textlcd_module`, `dht11`, `dht11_lcd_module` |
| 플랫폼 드라이버 + 디바이스 트리 오버레이, sysfs | `platform_drivers/` |
| mmap 지원 ledkey (커널 트리에 넣은 `02_kernel/kcci_ledkey`의 모듈 버전) | `ledkey_dev` |

### reference: 강사 제공 코드

| 폴더 | 내용 |
|---|---|
| [reference/driver_lecture](reference/driver_lecture) | 수업에서 배포된 드라이버 강의 코드. `03_drivers`의 같은 이름 폴더와 비교할 수 있고, 내가 따로 치지 않은 `ledkey_v3`~`v7`(플랫폼 드라이버 → 커널 내장 → 문자 디바이스 → sysfs → GPIO 레지스터 직접 접근), `fnd_4digit_clock_v2`~`v4`, `p432_ledkey_kmalloc_poll_single_process`도 들어 있습니다 |

## 폴더 구조

```text
01_uboot/
├─ u-boot.patch          start.S, common/Makefile 수정분
├─ cmd_kcci_led.c       U-Boot 명령 `led` (빌드에 들어가는 파일)
├─ cmd_kcci_ledkey.c    같은 명령의 변형: 키 값이 바뀔 때마다 표시만 하고 LED는 쓰지 않음
└─ build.sh
02_kernel/
├─ kernel.patch          syscall 테이블, Kconfig/Makefile, 로고 등록 수정분
├─ bcm2711_kcci_defconfig  savedefconfig로 줄인 설정 (기본값과 다른 항목만)
├─ syscall/              시스템 콜 구현 + 테스트 앱 (빌드되는 것은 ledkey_mysyscall.c)
└─ kcci_ledkey/          drivers/char 에 넣은 드라이버
03_drivers/              드라이버 + 테스트 앱 (각 폴더에 Makefile)
04_exam/
├─ ledkey_exam/          평가 과제 풀이 (poll + blocking I/O + ioctl + 커널 타이머)
└─ exam_practice/        연습문제, 내 풀이(try_*), 모범 답안(solutions)
05_yocto/meta-rpilinux/
reference/driver_lecture/   강사 제공 강의 코드
```

### 부팅 로고

`kernel.patch`는 `drivers/video/logo/logo_kcci_clut224.ppm`을 부팅 로고로 등록합니다. 실습에서 쓴 이미지는 저작권이 있는 캐릭터 그림이라 리포에 넣지 않았습니다. 다른 이미지를 쓰려면 224색 ASCII PPM으로 바꿔 같은 이름으로 두면 됩니다.

```bash
pngtopnm my_logo.png | ppmquant 224 | pnmnoraw > drivers/video/logo/logo_kcci_clut224.ppm
```

## 빌드

```bash
# U-Boot / 커널: 원본 트리에 패치 적용 후 빌드
cd u-boot && git apply ../01_uboot/u-boot.patch && cp ../01_uboot/cmd_kcci_led.c common/
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- rpi_4_32b_defconfig all -j4

cd linux && git apply ../02_kernel/kernel.patch   # 새 파일은 02_kernel/ 에서 복사
cp ../02_kernel/bcm2711_kcci_defconfig arch/arm/configs/
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- bcm2711_kcci_defconfig zImage -j4

# 드라이버: 각 폴더에서 (KDIR은 Makefile에서 커널 경로로 맞춤)
cd 03_drivers/p432_ledkey_poll && make
```

## 배운 점

- **부트로더 단계에서는 드라이버도 OS도 없다:** `start.S`에서 GPIO 베이스(`0xFE200000`)의 GPFSEL/GPSET/GPCLR/GPLEV 레지스터를 직접 써서 LED를 켜 보며, 커널 드라이버가 결국 같은 레지스터 접근을 감싸고 있다는 것을 확인했습니다.
- **같은 LED·key 장치를 계속 다시 만들었다:** `/dev/mem` mmap → 모듈 → 문자 디바이스 → ioctl → 인터럽트 → blocking I/O → poll 순서로 바꿔 가며, 응용이 바쁘게 기다리던(busy wait) 구조가 커널이 재우고 깨우는 구조로 바뀌는 과정을 따라갔습니다.
- **시스템 콜 하나를 추가하는 데도 손댈 곳이 여러 곳이다:** syscall 테이블, `syscalls.h`, `kernel/Makefile`을 함께 고쳐야 했고, 이 경험이 커널 트리 구조를 익히는 계기가 됐습니다. `syscall/`의 세 파일(`test_`, `led_`, `ledkey_mysyscall.c`)은 같은 `sys_mysyscall`을 단계별로 바꿔 본 것이고, `kernel/Makefile`에는 마지막 `ledkey_mysyscall.o`만 넣었습니다.
- **32비트 ARM은 시스템 콜 개수를 `syscall.tbl`에서 만든다:** `include/uapi/asm-generic/unistd.h`의 `__NR_syscalls`는 arm64처럼 공통 표를 쓰는 아키텍처용이라, 32비트 ARM 빌드에서는 `arch/arm/tools/syscall.tbl`로 생성된 `unistd-nr.h`(값 464)가 쓰였습니다. 처음에는 공통 헤더에 `464444`로 잘못 적었는데도 부팅이 됐던 이유가 이것이었고, 패치에는 `464`로 고쳐 두었습니다.
- **평가 대비 문제를 직접 만들었다:** 수업 예제를 범위별로 쪼개 "app은 주어지고 `*_dev.c`만 작성"하는 문제 4개를 만들고 시간을 재며 풀었습니다.
