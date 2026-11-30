#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/interrupt.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Developer");
MODULE_DESCRIPTION("DHT11 Temperature and Humidity Driver for Raspberry Pi 4");
MODULE_VERSION("1.0");

#define DEVICE_NAME "dht11"
//#define DHT11_GPIO 4  // 라즈베리파이 BCM GPIO 4번
#define DHT11_GPIO 516  // 라즈베리파이 BCM GPIO 4번

static int major_number;

// DHT11 데이터 읽기 함수 (1-Wire 커스텀 프로토콜 구현)
static int dht11_read_data(unsigned char *humidity, unsigned char *temperature) {
    unsigned char data[5] = {0, 0, 0, 0, 0};
    int i, j;
    unsigned long flags;

    // 1. MCU가 Start Signal 전송 (최소 18ms 동안 LOW 유지 후 HIGH로 변경)
    gpio_direction_output(DHT11_GPIO, 0);
    mdelay(20);  // 20ms 저전압 유지
    
    local_irq_save(flags); // 타이밍 유지를 위해 인터럽트 차단
    
    gpio_set_value(DHT11_GPIO, 1);
    udelay(30);   // 30us 대기
    
    gpio_direction_input(DHT11_GPIO); // 입력 모드로 전환하여 센서 응답 대기

    // 2. 센서의 응답 대기 (LOW 80us -> HIGH 80us)
    udelay(40);
    if (gpio_get_value(DHT11_GPIO)) {
        local_irq_restore(flags);
        return -1; // 응답 없음 (Timeout)
    }
    udelay(80);
    if (!gpio_get_value(DHT11_GPIO)) {
        local_irq_restore(flags);
        return -1; // 응답 없음 (Timeout)
    }

    // High 구간이 끝날 때까지 대기
    while (gpio_get_value(DHT11_GPIO)) {
        // 무한 루프 방지용 타임아웃 처리를 간단히 생략하거나 추가 가능
    }

    // 3. 40비트(5바이트) 데이터 읽기
    for (i = 0; i < 5; i++) {
        for (j = 7; j >= 0; j--) {
            // LOW 구간 시작 대기 (~50us)
            while (!gpio_get_value(DHT11_GPIO));

            // HIGH 구간의 길이를 측정해 0인지 1인지 판별
            // (0은 약 26-28us, 1은 약 70us 유지)
            udelay(40);
            if (gpio_get_value(DHT11_GPIO)) {
                data[i] |= (1 << j);
                // HIGH 구간 끝날 때까지 대기
                while (gpio_get_value(DHT11_GPIO));
            }
        }
    }

    local_irq_restore(flags); // 인터럽트 복구

    // 4. 체크섬(Checksum) 검증 (첫 4바이트의 합 = 5번째 바이트)
    if (data[4] == ((data[0] + data[1] + data[2] + data[3]) & 0xFF)) {
        *humidity = data[0];       // 습도 정수부
        *temperature = data[2];    // 온도 정수부
        return 0;
    }

    return -EIO; // 체크섬 에러
}

// 유저 애플리케이션에서 read() 시스템 콜을 호출할 때 실행
static ssize_t dht11_read(struct file *filep, char __user *buffer, size_t len, loff_t *offset) {
    unsigned char humidity = 0;
    unsigned char temperature = 0;
    char msg[64];
    int ret;

    if (len < 32) return -EINVAL;

    // 센서 값 읽기 시도 (최대 몇 번 재시도 로직을 넣으면 더 안정적입니다)
    ret = dht11_read_data(&humidity, &temperature);
    if (ret < 0) {
        return -EIO;
    }

    // 문자열 형태로 포맷팅하여 유저 앱으로 전달
    snprintf(msg, sizeof(msg), "Humidity: %d%%, Temperature: %dC\n", humidity, temperature);
    
    if (copy_to_user(buffer, msg, strlen(msg) + 1)) {
        return -EFAULT;
    }

    return strlen(msg);
}

static struct file_operations fops = {
    .owner = THIS_MODULE,
    .read = dht11_read,
};

static int __init dht11_init(void) {
    int ret;

    // GPIO 4번 요청 및 초기화
    ret = gpio_request(DHT11_GPIO, "DHT11");
    if (ret) {
        printk(KERN_ERR "DHT11: GPIO request failed\n");
        return ret;
    }

    // 디바이스 파일 등록 (Major 번호 자동 할당)
    major_number = register_chrdev(0, DEVICE_NAME, &fops);
    if (major_number < 0) {
        printk(KERN_ERR "DHT11: Failed to register a major number\n");
        gpio_free(DHT11_GPIO);
        return major_number;
    }

    printk(KERN_INFO "DHT11 Driver Loaded. Major Number: %d\n", major_number);
    return 0;
}

static void __exit dht11_exit(void) {
    unregister_chrdev(major_number, DEVICE_NAME);
    gpio_free(DHT11_GPIO);
    printk(KERN_INFO "DHT11 Driver Unloaded\n");
}

module_init(dht11_init);
module_exit(dht11_exit);
