# Q4. 응용 : LED 이동(rotate) 드라이버  (변형 문제)

Q3을 그대로 복붙해서는 안 풀리게 만든 변형 문제. **키에 따른 동작을 app이 아니라 드라이버가** 처리한다.

## 배포 파일 (수정 금지)
- `ledshift_app.c`, `ledshift.h`
- `ledkey_mod.c`, `ledkey_mod.h` (수업 `p432` 파일 그대로), `Makefile`

## 작성할 파일
- `ledshift_dev.c` (빈 뼈대)

## 요구사항
1. **insmod** : `key_irq_init()` 으로 키 인터럽트 등록, 타이머 초기화(시작 X), LED OFF
   - `module_param` `timerVal` (기본 50)
2. **open** : 상태 초기화 (led=0x01, dir=LEFT, paused=0, timer_val=timerVal, count=0) 후 **타이머 시작**
3. **release** : 타이머 정지, LED OFF
4. **write** : 1바이트를 현재 LED 패턴으로 설정 (0이면 무시)
5. **타이머** : 만료마다 패턴을 1비트 **회전(rotate)** 하고 출력, count++
   - LEFT : `0x80` 다음은 `0x01` (bit7이 bit0으로)
   - RIGHT : `0x01` 다음은 `0x80`
   - paused 상태면 이동하지 않지만 **타이머는 계속 돈다**
6. **read** : blocking. 키 번호(1~8) 1바이트를 돌려주고 `keyNum` 클리어.
   돌려주기 전에 **드라이버가 키 번호에 따라 상태를 바꾼다**
   | 키 | 동작 |
   |---|---|
   | 1 | dir = LEFT |
   | 2 | dir = RIGHT |
   | 3 | 빠르게 : timer_val /= 2 (최소 5) |
   | 4 | 느리게 : timer_val *= 2 (최대 200) |
   | 5 | paused = 1 (일시정지) |
   | 6 | paused = 0 (재개) |
   | 7,8 | 상태 변경 없음 |
7. **poll** : `keyNum` 이 있으면 `POLLIN | POLLRDNORM`
8. **ioctl**
   - `SHIFT_RESET` : open 때와 같은 초기 상태로 (타이머는 계속 동작)
   - `SHIFT_GETSTATE` : `shift_state` 를 돌려줌
   - 그 외 `-EINVAL`
9. 타이머 콜백 / read / write / ioctl 이 같은 상태(`shift_state`)를 건드리므로 **spinlock으로 보호**
   (`keyLock` 과는 별개의 spinlock을 하나 더 만들 것)

## (심화, 선택) 디바운스
키를 한 번 눌렀는데 채터링으로 인터럽트가 여러 번 들어오면 key3 한 번에 속도가 두 단계 이상 바뀐다.
`ledkey_mod.c` 는 수정할 수 없으니 **read 에서** 걸러본다.
- 마지막으로 처리한 키 후 20 jiffies(0.2초) 안에 들어온 키는 상태를 바꾸지 않고 **0을 돌려준다**
  (app은 0을 받으면 무시함)
- `jiffies`, `time_before()` 사용

## 테스트
```
mknod /dev/ledkey c 230 0
insmod ledshift_dev_pkg.ko
./ledshift_app 0x03
  -> XXXXXXOO 처럼 두 칸짜리 불빛이 이동
  key2 -> 방향 반대, key3 여러 번 -> 빨라짐(5에서 멈춤), key5 -> 멈춤, key6 -> 재개
  x [엔터] -> 0x01 로 리셋
  key8 -> 종료, LED 꺼짐
rmmod ledshift_dev_pkg
```

## 생각해볼 것
- 타이머 콜백(softirq)과 read(프로세스 컨텍스트)가 같은 spinlock을 쓸 때, read 쪽은 `spin_lock()` 으로 충분한가?
- 수업 `ledkey_mod.c` 는 `flags` 를 **전역변수**로 두고 `spin_lock_irqsave(&keyLock, flags)` 에 쓴다.
  이 문제처럼 spinlock이 두 개(`keyLock`, 내가 만든 락)일 때 둘 다 같은 전역 `flags` 를 쓰면,
  CPU0 이 keyLock 을 잡은 사이 CPU1 이 다른 락을 잡으면서 `flags` 를 덮어쓸 수 있다. 그 결과는?
  (정답 코드는 dev.c 에서 지역변수 flags 사용)
