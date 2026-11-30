SUMMARY = "Custom files for pi user"
LICENSE = "CLOSED"

# 파일이 위치할 디렉토리 정의 (예: files 폴더 안에 저장할 파일들을 둠)
SRC_URI = "\
		   file://iot_client \
           file://hello.c \
           "

S = "${WORKDIR}"

do_install() {
    # /home/pi 디렉토리 생성
    install -d ${D}/home/pi
    
    # 파일 복사 및 권한 부여
    install -m 0755 ${WORKDIR}/iot_client ${D}/home/pi/iot_client
    install -m 0644 ${WORKDIR}/hello.c ${D}/home/pi/hello.c
    
    # pi 계정 소유권 지정 (UID 1000은 보통 첫 번째 일반 사용자)
#    chown -R 1000:1000 ${D}/home/pi
	chown -R root:root ${D}/home/pi
}

# 최종 루트팩에 포함될 경로 지정
FILES:${PN} += "/home/pi/*"
