# 디바이스 드라이버 평가 대비 연습문제

평가 범위: **ioctl / 커널타이머 / 인터럽트 / blocking I/O / 입출력다중화(poll)**
형식: app(+헤더, ledkey_mod, Makefile)은 주어지고 **`*_dev.c`만 작성** → app이 동작하면 통과

| 문제 | 범위 | 작성할 파일 |
|---|---|---|
| `q1_ioctl_timer` | ioctl + 커널타이머 | `ioctl_timer_dev.c` |
| `q2_int_blockio` | 인터럽트 + blocking/non-blocking read | `int_blockio_dev.c` |
| `q3_timer_int_poll` | **종합** (타이머+ioctl+인터럽트+blockio+poll) — 시험과 가장 비슷 | `kerneltimer_poll_dev.c` |
| `q4_ledshift_variant` | 종합 변형 (드라이버가 키에 따라 상태 변경, spinlock 2개) | `ledshift_dev.c` |

각 디렉토리의 `README.md`가 문제지. 정답은 `solutions/` 에 있으니 다 풀고 비교할 것.

## 공통
- `ledkey_mod.c` / `Makefile` / 빈 뼈대는 **수업 파일 그대로**
  - Q1 : `p302` 의 `ledkey_mod.c` (GPIO만, 헤더 없음 → dev.c에서 `extern`)
  - Q2~Q4 : `p432` 의 `ledkey_mod.c`, `ledkey_mod.h` (ISR, `key_irq_init()`, `keyNum`, `keyLock`, `flags`, `WaitQueue_Read` 포함)
  - 빈 뼈대 : Q1은 `p336`/`p302` 템플릿, Q2~Q4는 `p432` 템플릿에서 기능만 뺀 것
- 모든 문제 major 230
  ```
  mknod /dev/kerneltimer c 230 0   # Q1
  mknod /dev/ledkey c 230 0        # Q2~Q4
  ```
- `make` 하면 `.ko` 와 app 이 `/srv/nfs` 로 복사됨

## 연습 방법 (시험처럼)
1. 디렉토리를 통째로 복사해서 시작 (`cp -r q3_timer_int_poll ~/try_q3`)
2. **참고 디렉토리(p302, p336, p399, p432) 보면서** 시간 재고 풀기 (Q3 목표 40분 이내)
3. 다 되면 `diff ~/try_q3/kerneltimer_poll_dev.c solutions/q3_timer_int_poll/`

## 자주 틀리는 것 체크리스트
- [ ] Makefile `$(MOD)-objs` 의 파일명 = 내 dev.c 파일명 (모듈명과 같으면 안 됨)
- [ ] `timer_setup()` 은 한 번만, rmmod/release 에서 `del_timer_sync()`
- [ ] 타이머 콜백에서 `mod_timer()` 로 재등록해야 반복됨
- [ ] rmmod 에서 `key_irq_deinit()` 빠뜨리지 않기 (빠지면 다음 insmod 실패)
- [ ] `ledkey_mod.c` 의 전역변수는 `extern` 선언 (`extern struct wait_queue_head WaitQueue_Read;`)
- [ ] ISR/타이머 콜백 안에서 sleep 금지 (`copy_to_user`, `kmalloc(GFP_KERNEL)`, `del_timer_sync` X)
- [ ] `wait_event_interruptible` 리턴값 확인 → `-ERESTARTSYS`
- [ ] `O_NONBLOCK` 이면 기다리지 않고 바로 리턴
- [ ] poll: `poll_wait()` 호출 + 조건 맞으면 `POLLIN | POLLRDNORM`
- [ ] ioctl: `_IOC_TYPE` / `_IOC_NR` 검사, 데이터 있는 명령은 `copy_from_user` / `copy_to_user`
- [ ] 읽은 키값 클리어 안 하면 poll이 계속 POLLIN → app 무한 출력
