#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/interrupt.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/of_gpio.h>

#define DEVICE_NAME "dht11"

static int major_number;
static int dht11_gpio = -1;

// DHT11 프로토콜 읽기 함수
static int dht11_read_data(unsigned char *humidity, unsigned char *temperature) {
    unsigned char data[5] = {0, 0, 0, 0, 0};
    int i, j;
    unsigned long flags;

    if (!gpio_is_valid(dht11_gpio)) return -EINVAL;

    // 1. Start Signal 전송
    gpio_direction_output(dht11_gpio, 0);
    mdelay(20);
    
    local_irq_save(flags);
    
    gpio_set_value(dht11_gpio, 1);
    udelay(30);
    
    gpio_direction_input(dht11_gpio);

    // 2. 센서 응답 대기
    udelay(40);
    if (gpio_get_value(dht11_gpio)) {
        local_irq_restore(flags);
        return -1;
    }
    udelay(80);
    if (!gpio_get_value(dht11_gpio)) {
        local_irq_restore(flags);
        return -1;
    }

    while (gpio_get_value(dht11_gpio));

    // 3. 40비트 데이터 읽기
    for (i = 0; i < 5; i++) {
        for (j = 7; j >= 0; j--) {
            while (!gpio_get_value(dht11_gpio));
            udelay(40);
            if (gpio_get_value(dht11_gpio)) {
                data[i] |= (1 << j);
                while (gpio_get_value(dht11_gpio));
            }
        }
    }

    local_irq_restore(flags);

    // 4. 체크섬 확인
    if (data[4] == ((data[0] + data[1] + data[2] + data[3]) & 0xFF)) {
        *humidity = data[0];
        *temperature = data[2];
        return 0;
    }

    return -EIO;
}

static ssize_t dht11_read(struct file *filep, char __user *buffer, size_t len, loff_t *offset) {
    unsigned char humidity = 0;
    unsigned char temperature = 0;
    char msg[64];
    int ret;

    if (len < 32) return -EINVAL;

    ret = dht11_read_data(&humidity, &temperature);
    if (ret < 0) return -EIO;

    snprintf(msg, sizeof(msg), "Humidity: %d%%, Temperature: %dC\n", humidity, temperature);
    
    if (copy_to_user(buffer, msg, strlen(msg) + 1)) return -EFAULT;

    return strlen(msg);
}

static struct file_operations fops = {
    .owner = THIS_MODULE,
    .read = dht11_read,
};

// 디바이스 트리 매칭을 통해 프로브(Probe) 함수 실행
static int dht11_probe(struct platform_device *pdev) {
    struct device *dev = &pdev->dev;
    int ret;

    // 디바이스 트리에서 gpio 속성 읽기
    dht11_gpio = of_get_named_gpio(dev->of_node, "gpios", 0);
    if (!gpio_is_valid(dht11_gpio)) {
        dev_err(dev, "Failed to get GPIO from device tree\n");
        return -EINVAL;
    }

    ret = devm_gpio_request(dev, dht11_gpio, "DHT11");
    if (ret) {
        dev_err(dev, "GPIO request failed\n");
        return ret;
    }

    // 디바이스 파일 생성
    major_number = register_chrdev(0, DEVICE_NAME, &fops);
    if (major_number < 0) return major_number;

    dev_info(dev, "DHT11 Platform Driver Probed. GPIO: %d, Major: %d\n", dht11_gpio, major_number);
    return 0;
}

static void dht11_remove(struct platform_device *pdev) {
    unregister_chrdev(major_number, DEVICE_NAME);
    dev_info(&pdev->dev, "DHT11 Platform Driver Removed\n");
}

// 디바이스 트리 호환 테이블
static const struct of_device_id dht11_of_match[] = {
    { .compatible = "kcci,dht11", },
    { /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, dht11_of_match);

static struct platform_driver dht11_driver = {
    .probe = dht11_probe,
    .remove = dht11_remove,
    .driver = {
        .name = "dht11_sensor",
        .of_match_table = dht11_of_match,
    },
};

module_platform_driver(dht11_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Developer");
MODULE_DESCRIPTION("DHT11 Driver with Device Tree Support");
MODULE_VERSION("2.0");

