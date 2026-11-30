# 애플리케이션 및 모듈 이름 정의
APP  = ledkey_poll_app
APP1 = ledkey_select_app
MOD  = ledkey_poll_dev_pkg

# 커널 모듈 오브젝트 설정 (ledkey_poll_dev.c + ledkey_mod.c = ledkey_poll_dev_pkg.o)
obj-m += $(MOD).o
$(MOD)-objs = ledkey_poll_dev.o ledkey_mod.o

# 빌드 환경 설정
KDIR   := /home/ubuntu/pi_bsp/kernel/linux
PWD    := $(shell pwd)
NFSDIR := /srv/nfs_pi

# 크로스 컴파일러 설정 (변수로 분리하여 유지보수 용이)
CC     = arm-linux-gnueabihf-gcc

# 기본 타겟
all: $(MOD).ko $(APP) $(APP1)

# 1. 커널 모듈 빌드
$(MOD).ko:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- modules
	cp $(MOD).ko $(NFSDIR)

# 2. 첫 번째 앱 빌드 (ledkey_poll_app.c -> ledkey_poll_app)
$(APP): $(APP).c
	$(CC) -o $(APP) $(APP).c
	cp $(APP) $(NFSDIR)

# 3. 두 번째 앱 빌드 (ledkey_select_app.c -> ledkey_select_app)
$(APP1): $(APP1).c
	$(CC) -o $(APP1) $(APP1).c
	cp $(APP1) $(NFSDIR)
	# 두 번째 앱까지 복사되면 NFSDIR 복사 완료 메시지 출력
	@echo "=== Build and Copy to NFS completed successfully! ==="

# 4. 전체 클린 (모듈 정리 + 앱 파일 삭제)
clean: app_clean
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=arm CROSS_COMPILE=$(CC)- clean

# 앱 바이너리 파일 삭제
app_clean:
	rm -rf $(APP) $(APP1)

# 가짜 타겟(Pseudo-target) 선언 (파일 이름과 명령어가 충돌하는 것 방지)
.PHONY: all clean app_clean
