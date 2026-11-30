# Q1. ioctl로 커널 타이머 제어하기  (ioctl + kernel timer)

참고: `p302_ioctl_ledkey`, `p336_kerneltimer_led_dev`

## 배포 파일 (수정 금지)
- `ioctl_timer_app.c`, `ioctl_timer.h`
- `ledkey_mod.c` (수업 `p302` 파일 그대로, GPIO 함수만 있음. 헤더 없이 dev.c에서 `extern` 으로 선언)
- `Makefile`

## 작성할 파일
- `ioctl_timer_dev.c` (지금은 빈 뼈대)

## 요구사항
1. `insmod` 시 LED는 모두 OFF, 타이머는 **동작하지 않는다**.
   - 타이머 기본 주기는 `module_param`으로 받는 `timerVal` (기본값 50 = 0.5초)
2. `write()` : 1바이트를 받아 LED에 즉시 출력하고, 그 값을 타이머가 토글할 기준값(ledVal)으로 저장
3. `read()` : 현재 키 상태(`key_read_val()`) 1바이트를 돌려준다 (블로킹 아님)
4. `ioctl()`
   | cmd | 동작 |
   |---|---|
   | `TIMER_START` | 타이머 시작. 만료될 때마다 ledVal을 **보수(~)** 취해 LED 출력. 이미 동작 중이면 무시 |
   | `TIMER_STOP` | 타이머 정지 (LED는 마지막 상태 유지). 이미 정지면 무시 |
   | `TIMER_VALUE` | `timer_info.timer_val`로 주기 변경. **0이면 `-EINVAL`** |
   | `TIMER_GETSTATE` | `timer_val`, 현재 `led_val`, `running` 을 `timer_info`로 돌려준다 |
   | 그 외 | magic / 번호 검사해서 `-EINVAL` |
5. `rmmod` 시 타이머 정지, LED OFF, 자원 해제

## 테스트
```
# 타깃(라즈베리파이)
mknod /dev/kerneltimer c 230 0
insmod ioctl_timer_dev_pkg.ko
./ioctl_timer_app 0x0f 50                  # app이 시작할 때 TIMER_VALUE로 주기를 50으로 설정함
cmd> g        -> timer_val:50 running:1 ...
cmd> t 10     -> 빠르게 깜빡
cmd> p        -> 멈춤
cmd> t 0      -> ioctl 에러(Invalid argument) 출력되어야 함
cmd> q
rmmod ioctl_timer_dev_pkg
```

## 체크 포인트
- `timer_setup()`은 init에서 한 번, 시작은 `mod_timer()`, 정지는 `del_timer_sync()`
- 타이머가 돌고 있는지 상태 변수를 따로 두거나 `timer_pending()` 사용
- `_IOC_TYPE`, `_IOC_NR`, `_IOC_SIZE`, `copy_from_user`/`copy_to_user`
