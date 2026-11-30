#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/gpio/consumer.h>
#include <linux/of.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>

#define NUM_LEDS 8
#define DEVICE_NAME "multi_ledkey"

struct multi_ledkey_data {
    struct gpio_desc *leds[NUM_LEDS];
    struct gpio_desc *keys[NUM_LEDS];
    
    dev_t devt;
    struct cdev cdev;
    struct class *ledkey_class;
    struct device *ledkey_device;
};

// 드라이버 전역 데이터 포인터 (probe 시 설정)
static struct multi_ledkey_data *g_ledkey_data;

// CLI 앱에서 write() 호출 시 (LED 제어)
static ssize_t multi_ledkey_write(struct file *file, const char __user *buf, size_t count, loff_t *ppos)
{
    struct multi_ledkey_data *data = g_ledkey_data;
    unsigned char val;
    int i;

    if (!data || count == 0)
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
    struct multi_ledkey_data *data = g_ledkey_data;
    unsigned char key_val = 0;
    int i;

    if (!data)
        return -ENODEV;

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

    dev_info(dev, "Multi-LED & Keys Char Driver Probe Start\n");

    data = devm_kzalloc(dev, sizeof(struct multi_ledkey_data), GFP_KERNEL);
    if (!data)
        return -ENOMEM;

    // 1. Device Tree로부터 "leds" GPIO 가져오기 (출력 모드)
    for (i = 0; i < NUM_LEDS; i++) {
        data->leds[i] = devm_gpiod_get_index(dev, "leds", i, GPIOD_OUT_LOW);
        if (IS_ERR(data->leds[i])) {
            dev_err(dev, "Failed to get LED GPIO index %d\n", i);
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

    // 3. 캐릭터 디바이스 메이저/마이너 번호 동적 할당
    ret = alloc_chrdev_region(&data->devt, 0, 1, DEVICE_NAME);
    if (ret < 0) {
        dev_err(dev, "Failed to allocate chrdev region\n");
        return ret;
    }

    // 4. cdev 구조체 초기화 및 등록
    cdev_init(&data->cdev, &multi_ledkey_fops);
    data->cdev.owner = THIS_MODULE;
    ret = cdev_add(&data->cdev, data->devt, 1);
    if (ret < 0) {
        dev_err(dev, "Failed to add cdev\n");
        goto unregister_chrdev;
    }

    // 5. udev가 자동으로 /dev/multi_ledkey 노드를 생성할 수 있도록 클래스 및 디바이스 생성
    data->ledkey_class = class_create(DEVICE_NAME);
    if (IS_ERR(data->ledkey_class)) {
        ret = PTR_ERR(data->ledkey_class);
        dev_err(dev, "Failed to create class\n");
        goto del_cdev;
    }

    data->ledkey_device = device_create(data->ledkey_class, NULL, data->devt, NULL, DEVICE_NAME);
    if (IS_ERR(data->ledkey_device)) {
        ret = PTR_ERR(data->ledkey_device);
        dev_err(dev, "Failed to create device\n");
        goto destroy_class;
    }

    platform_set_drvdata(pdev, data);
    g_ledkey_data = data;

    dev_info(dev, "Multi-LED & Keys Char Driver Probe Success (/dev/%s)\n", DEVICE_NAME);
    return 0;

destroy_class:
    class_destroy(data->ledkey_class);
del_cdev:
    cdev_del(&data->cdev);
unregister_chrdev:
    unregister_chrdev_region(data->devt, 1);
    return ret;
}

static void __exit multi_ledkey_remove(struct platform_device *pdev)
{
    struct multi_ledkey_data *data = platform_get_drvdata(pdev);

    if (data) {
        device_destroy(data->ledkey_class, data->devt);
        class_destroy(data->ledkey_class);
        cdev_del(&data->cdev);
        unregister_chrdev_region(data->devt, 1);
        g_ledkey_data = NULL;
    }
    dev_info(&pdev->dev, "Multi-LED & Keys Char Driver Removed\n");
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

// 빌드 인(Built-in)을 위한 진입/퇴출 함수 정의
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
MODULE_DESCRIPTION("Built-in Character Device Driver for Multi-LED & Keys");
MODULE_VERSION("0.5");
