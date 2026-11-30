# Q3. 종합 : 커널타이머 + ioctl + 키 인터럽트 + blocking I/O + poll

**시험에 가장 가까운 형태.** Q1, Q2를 합치고 poll을 추가하면 된다.

참고: `p336_kerneltimer_led_dev`, `p302_ioctl_ledkey`, `p399_ledkey_blockio`, `p432_ledkey_blockio_poll`

## 배포 파일 (수정 금지)
- `kerneltimer_poll_app.c`, `kerneltimer_ioctl.h`
- `ledkey_mod.c`, `ledkey_mod.h` (수업 `p432` 파일 그대로. ISR, `key_irq_init()`, `keyNum`, `keyLock`, `WaitQueue_Read` 포함)
- `Makefile`

## 작성할 파일
- `kerneltimer_poll_dev.c` (빈 뼈대)

## 요구사항
1. **insmod**
   - `key_irq_init()` 으로 키 인터럽트 등록
   - 타이머 초기화 (아직 시작하지 않음), LED OFF
   - `module_param` `timerVal` (기본 100 = 1초)
2. **write** : 1바이트를 LED 기준값(ledVal)으로 저장하고 즉시 출력
3. **ioctl**
   - `TIMER_START` : 타이머 시작, 만료마다 ledVal을 보수 취해 출력 (on/off 반복)
   - `TIMER_STOP` : 타이머 정지
   - `TIMER_VALUE` : 주기 변경 (`keyled_data.timer_val`), 0 이면 `-EINVAL`
   - 잘못된 cmd 는 `-EINVAL`
4. **키 ISR** : `ledkey_mod.c` 에 이미 있음 (키 번호 저장 + 대기큐 깨우기). 전역변수는 `extern` 으로 사용
5. **read** : blocking / O_NONBLOCK 둘 다 지원 (Q2와 동일). 읽은 뒤 키값 클리어
6. **poll** : 키가 눌려 있으면(`keyNum != 0`) `POLLIN | POLLRDNORM`
7. **release** : 타이머 정지, LED OFF  ← app 종료하면 LED가 꺼져야 함
8. **rmmod** : 모든 자원 해제

> app은 `O_NONBLOCK`으로 open 하므로 read에서 잠들지 않는다. 그래서 poll이 제대로 안 되면
> `key_no : 0` 이나 `FAIL` 메시지가 찍힌다.

## 테스트
```
mknod /dev/ledkey c 230 0
insmod kerneltimer_poll_dev_pkg.ko
./kerneltimer_poll_app 0x55 50      # 0x55 <-> 0xaa 0.5초마다 반복
  키1 누름 -> 0x01 <-> 0xfe 반복
  20 [엔터] -> 빨라짐
  s [엔터] -> 멈춤,  r [엔터] -> 다시
  0 [엔터] -> ioctl: Invalid argument
  아무것도 안 하면 2초마다 poll time out
  키8 -> 종료, LED 꺼짐
rmmod kerneltimer_poll_dev_pkg
```

## 체크 포인트
- `poll_wait(filp, &WaitQueue_Read, wait)` 는 **조건과 상관없이** 호출해도 된다 (등록만 함)
- 타이머 콜백과 ISR은 둘 다 인터럽트 컨텍스트 → sleep 금지
- release 에서 `del_timer_sync`, exit 에서도 한 번 더 (중복 호출 안전)
