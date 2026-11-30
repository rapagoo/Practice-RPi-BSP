SUMMARY = "A custom image for Raspberry Pi"
LICENSE = "CLOSED"
LIC_FILES_CHKSUM = ""

# core-image와 extrausers 클래스 상속
inherit core-image extrausers

# 1. 이미지에 포함할 패키지들을 모아두는 곳입니다.
# 여기에 rpilinux-files와 필요한 툴들을 함께 적어주시면 됩니다.
IMAGE_INSTALL += " \
    packagegroup-core-boot \
    ${CORE_IMAGE_EXTRA_INSTALL} \
    libstdc++ \
    mtd-utils \
    python3 \
    gcc \
    g++ \
    libgcc \
    libc-dev \
    binutils \
    make \
    openssh \
    openssh-sftp-server \
    openssl \
    rpilinux-files \
"

# 2. pi 계정 생성 설정
EXTRA_USERS_PARAMS = "\
    useradd -m -s /bin/sh pi; \
"
