#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/gpio/consumer.h>
#include <linux/of.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>

#define NUM_LEDS 8

struct multi_led_data {
    struct gpio_desc *leds[NUM_LEDS];
    struct miscdevice miscdev;
};

// CLI 앱에서 write() 호출 시 실행되는 함수
static ssize_t multi_led_write(struct file *file, const char __user *buf, size_t count, loff_t *ppos)
{
    struct multi_led_data *data = container_of(file->private_data, struct multi_led_data, miscdev);
    unsigned char val;
    int i;

    if (count == 0)
        return -EINVAL;

    // 사용자 공간으로부터 1바이트 바이너리 값 가져오기
    if (copy_from_user(&val, buf, 1))
        return -EFAULT;

    // 8비트 값(Bit 0 ~ Bit 7)을 각 LED GPIO에 매핑하여 출력
    // Bit 0 = leds[0], Bit 1 = leds[1], ..., Bit 7 = leds[7]
    for (i = 0; i < NUM_LEDS; i++) {
        int state = (val >> i) & 0x01;
        gpiod_set_value(data->leds[i], state);
    }

    pr_info("Multi-LED: Written value 0x%02X\n", val);
    return count;
}

// CLI 앱에서 read() 호출 시 현재 LED 상태(8비트 값)를 읽어가는 함수
static ssize_t multi_led_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
    struct multi_led_data *data = container_of(file->private_data, struct multi_led_data, miscdev);
    unsigned char val = 0;
    int i;

    if (*ppos > 0)
        return 0; // EOF

    // 현재 켜져 있는 LED 상태를 8비트 값으로 조합
    for (i = 0; i < NUM_LEDS; i++) {
        if (gpiod_get_value(data->leds[i])) {
            val |= (1 << i);
        }
    }

    if (count < 1)
        return -EINVAL;

    if (copy_to_user(buf, &val, 1))
        return -EFAULT;

    *ppos = 1;
    return 1;
}

static int multi_led_open(struct inode *inode, struct file *file)
{
    return 0;
}

static int multi_led_release(struct inode *inode, struct file *file)
{
    return 0;
}

static const struct file_operations multi_led_fops = {
    .owner   = THIS_MODULE,
    .write   = multi_led_write,
    .read    = multi_led_read,
    .open    = multi_led_open,
    .release = multi_led_release,
};

static int multi_led_probe(struct platform_device *pdev)
{
    struct device *dev = &pdev->dev;
    struct multi_led_data *data;
    int i, ret;

    dev_info(dev, "Multi-LED Char Driver Probe Start\n");

    data = devm_kzalloc(dev, sizeof(struct multi_led_data), GFP_KERNEL);
    if (!data)
        return -ENOMEM;

    // Device Tree로부터 "leds" GPIO 가져오기 (출력 모드, 초기값 LOW)
    for (i = 0; i < NUM_LEDS; i++) {
        data->leds[i] = devm_gpiod_get_index(dev, "leds", i, GPIOD_OUT_LOW);
        if (IS_ERR(data->leds[i])) {
            dev_err(dev, "Failed to get GPIO index %d\n", i);
            return PTR_ERR(data->leds[i]);
        }
    }

    // Misc 디바이스 등록 (/dev/multi_led 노드가 자동으로 생성됨)
    data->miscdev.minor = MISC_DYNAMIC_MINOR;
    data->miscdev.name  = "multi_led";
    data->miscdev.fops  = &multi_led_fops;

    ret = misc_register(&data->miscdev);
    if (ret) {
        dev_err(dev, "Failed to register misc device\n");
        return ret;
    }

    platform_set_drvdata(pdev, data);

    dev_info(dev, "Multi-LED Char Driver Probe Success (/dev/multi_led)\n");
    return 0;
}

static void multi_led_remove(struct platform_device *pdev)
{
    struct multi_led_data *data = platform_get_drvdata(pdev);
    
    misc_deregister(&data->miscdev);
    dev_info(&pdev->dev, "Multi-LED Driver Removed\n");
}

static const struct of_device_id multi_led_dt_match[] = {
    { .compatible = "kcci,multi-led", },
    { },
};
MODULE_DEVICE_TABLE(of, multi_led_dt_match);

static struct platform_driver multi_led_driver = {
    .probe = multi_led_probe,
    .remove = multi_led_remove,
    .driver = {
        .name = "multi-led-driver",
        .of_match_table = multi_led_dt_match,
    },
};

module_platform_driver(multi_led_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("KCCI");
MODULE_DESCRIPTION("Char Device Tree based Multi-LED Driver");
MODULE_VERSION("1.2");
