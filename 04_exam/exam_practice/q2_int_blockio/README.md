# Q2. 키 인터럽트 + Blocking I/O

참고: `p369_ledkey_int`, `p399_ledkey_blockio`, `p432_ledkey_blockio_poll`

## 배포 파일 (수정 금지)
- `int_blockio_app.c`
- `ledkey_mod.c`, `ledkey_mod.h` (수업 `p432` 파일 그대로)
  - `key_isr()`, `key_irq_init()`, `key_irq_deinit()` 가 이미 들어있음
  - ISR은 눌린 키 번호(1~8)를 전역변수 `keyNum` 에 저장하고 `WaitQueue_Read` 를 깨운다
  - 전역 : `int keyNum`, `spinlock_t keyLock`, `unsigned long flags`, `WaitQueue_Read`
- `Makefile`

## 작성할 파일
- `int_blockio_dev.c` (수업 템플릿 형태의 빈 뼈대)

## 요구사항
1. `insmod` 시 `key_irq_init()` 으로 키 인터럽트 등록, LED OFF
   - `ledkey_init()` 이 먼저 (GPIO 매핑이 되어 있어야 함)
2. `ledkey_mod.c` 의 전역변수를 `extern` 으로 가져와서 사용
3. `read()`
   - **blocking** 모드: 키가 눌릴 때까지 잠든다. 시그널(Ctrl+C)로 깨면 `-ERESTARTSYS`
   - **O_NONBLOCK** 모드: 바로 리턴 (눌린 키 없으면 0을 돌려줌)
   - 키 번호를 돌려준 뒤에는 `keyNum` 을 0으로 클리어 (spinlock 안에서)
4. `write()` : 1바이트 LED 출력
5. `rmmod` 시 `key_irq_deinit()` 포함 모든 자원 해제

## 테스트
```
mknod /dev/ledkey c 230 0
insmod int_blockio_dev_pkg.ko
cat /proc/interrupts | grep irqKey   # irqKey0~irqKey7 보여야 함
./int_blockio_app b    # 키 누를 때마다만 출력. top 으로 보면 CPU 0%
./int_blockio_app n    # "no key..." 가 계속 찍히다가 키 누르면 반응
rmmod int_blockio_dev_pkg
cat /proc/interrupts | grep irqKey   # 아무것도 안 나와야 함
```

## 체크 포인트
- `extern struct wait_queue_head WaitQueue_Read;`
- `wait_event_interruptible`, `filp->f_flags & O_NONBLOCK`
- insmod → rmmod → insmod 를 반복해도 에러가 없어야 함 (`free_irq` 빠지면 두 번째 insmod 실패)
