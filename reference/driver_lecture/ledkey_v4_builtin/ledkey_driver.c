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

struct multi_ledkey_data {
    struct gpio_desc *leds[NUM_LEDS];
    struct gpio_desc *keys[NUM_LEDS];
    struct miscdevice miscdev;
};

// CLI 앱에서 write() 호출 시 (LED 제어)
static ssize_t multi_ledkey_write(struct file *file, const char __user *buf, size_t count, loff_t *ppos)
{
    struct multi_ledkey_data *data = container_of(file->private_data, struct multi_ledkey_data, miscdev);
    unsigned char val;
    int i;

    if (count == 0)
        return -EINVAL;

    if (copy_from_user(&val, buf, 1))
        return -EFAULT;

    for (i = 0; i < NUM_LEDS; i++) {
        int state = (val >> i) & 0x01;
        gpiod_set_value(data->leds[i], state);
    }

    return count;
}

// CLI 앱에서 read() 호출 시 (8개의 키 상태를 읽어 8비트 값으로 리턴)
static ssize_t multi_ledkey_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
    struct multi_ledkey_data *data = container_of(file->private_data, struct multi_ledkey_data, miscdev);
    unsigned char key_val = 0;
    int i;

    // 8개의 키 GPIO 상태를 읽어 8비트 값으로 조합
    for (i = 0; i < NUM_LEDS; i++) {
        if (gpiod_get_value(data->keys[i])) {
            key_val |= (1 << i);
        }
    }

    if (copy_to_user(buf, &key_val, 1))
        return -EFAULT;

    return 1;
}

static int multi_ledkey_open(struct inode *inode, struct file *file)
{
    return 0;
}

static int multi_ledkey_release(struct inode *inode, struct file *file)
{
    return 0;
}

static const struct file_operations multi_ledkey_fops = {
    .owner   = THIS_MODULE,
    .write   = multi_ledkey_write,
    .read    = multi_ledkey_read,
    .open    = multi_ledkey_open,
    .release = multi_ledkey_release,
};

static int __init multi_ledkey_probe(struct platform_device *pdev)
{
    struct device *dev = &pdev->dev;
    struct multi_ledkey_data *data;
    int i, ret;

    dev_info(dev, "Multi-LED & Keys Driver Probe Start\n");

    data = devm_kzalloc(dev, sizeof(struct multi_ledkey_data), GFP_KERNEL);
    if (!data)
        return -ENOMEM;

    // 1. Device Tree로부터 "ledkey" GPIO 가져오기 (출력 모드)
    for (i = 0; i < NUM_LEDS; i++) {
        data->leds[i] = devm_gpiod_get_index(dev, "leds", i, GPIOD_OUT_LOW);
        if (IS_ERR(data->leds[i])) {
            dev_err(dev, "Failed to get LED Key GPIO index %d\n", i);
            return PTR_ERR(data->leds[i]);
        }
    }

    // 2. Device Tree로부터 "keys" GPIO 가져오기 (입력 모드)
    for (i = 0; i < NUM_LEDS; i++) {
        data->keys[i] = devm_gpiod_get_index(dev, "keys", i, GPIOD_IN);
        if (IS_ERR(data->keys[i])) {
            dev_err(dev, "Failed to get Key GPIO index %d\n", i);
            return PTR_ERR(data->keys[i]);
        }
    }

    data->miscdev.minor = MISC_DYNAMIC_MINOR;
    data->miscdev.name  = "multi_ledkey";
    data->miscdev.fops  = &multi_ledkey_fops;

    ret = misc_register(&data->miscdev);
    if (ret) {
        dev_err(dev, "Failed to register misc device\n");
        return ret;
    }

    platform_set_drvdata(pdev, data);

    dev_info(dev, "Multi-LED & Keys Driver Probe Success (/dev/multi_ledkey)\n");
    return 0;
}

static void __exit multi_ledkey_remove(struct platform_device *pdev)
{
    struct multi_ledkey_data *data = platform_get_drvdata(pdev);

    misc_deregister(&data->miscdev);
    dev_info(&pdev->dev, "Multi-LED Driver Removed\n");
}

static const struct of_device_id multi_ledkey_dt_match[] = {
    { .compatible = "kcci,multi-ledkey", },
    { },
};
MODULE_DEVICE_TABLE(of, multi_ledkey_dt_match);

static struct platform_driver multi_ledkey_driver = {
    .probe = multi_ledkey_probe,
    .remove = multi_ledkey_remove,
    .driver = {
        .name = "multi-ledkey-driver",
        .of_match_table = multi_ledkey_dt_match,
    },
};

// 빌드 인(Built-in)을 위한 명시적 진입/퇴출 함수 정의
static int __init multi_ledkey_init(void)
{
    return platform_driver_register(&multi_ledkey_driver);
}
module_init(multi_ledkey_init);

static void __exit multi_ledkey_exit(void)
{
    platform_driver_unregister(&multi_ledkey_driver);
}
module_exit(multi_ledkey_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("KCCI");
MODULE_DESCRIPTION("Built-in Device Tree based Multi-LED & Keys Driver");
MODULE_VERSION("1.4");
