#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/gpio/consumer.h>
#include <linux/of.h>
#include <linux/delay.h>

#define NUM_LEDS 8

struct multi_led_data {
    struct gpio_desc *leds[NUM_LEDS];
};

static int multi_led_probe(struct platform_device *pdev)
{
    struct device *dev = &pdev->dev;
    struct multi_led_data *data;
    int i;

    dev_info(dev, "Multi-LED Driver Probe Start\n");

    // 메모리 할당 및 Device Tree로부터 "leds" GPIO 가져오기 (초기값 LOW)
    data = devm_kzalloc(dev, sizeof(struct multi_led_data), GFP_KERNEL);
    if (!data)
        return -ENOMEM;

    for (i = 0; i < NUM_LEDS; i++) {
        data->leds[i] = devm_gpiod_get_index(dev, "leds", i, GPIOD_OUT_LOW);
        if (IS_ERR(data->leds[i])) {
            dev_err(dev, "Failed to get GPIO index %d\n", i);
            return PTR_ERR(data->leds[i]);
        }
    }

    platform_set_drvdata(pdev, data);

    //전체 LED를 한 번 켜고 1초 뒤에 끄기
    for (i = 0; i < NUM_LEDS; i++) {
        gpiod_set_value(data->leds[i], 1);
    }
    dev_info(dev, "All LEDs ON\n");
    msleep(1000);

    for (i = 0; i < NUM_LEDS; i++) {
        gpiod_set_value(data->leds[i], 0);
    }
    dev_info(dev, "All LEDs OFF\n");

    dev_info(dev, "Multi-LED Driver Probe Success\n");
    return 0;
}

static void multi_led_remove(struct platform_device *pdev)
{
	struct multi_led_data *data = platform_get_drvdata(pdev);
    int i;

    // 모듈 제거 시 모든 LED 끄기
    if (data) {
        for (i = 0; i < NUM_LEDS; i++) {
            if (!IS_ERR_OR_NULL(data->leds[i]))
                gpiod_set_value(data->leds[i], 0);
        }
    }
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
MODULE_DESCRIPTION("Simple Device Tree based LED Driver");
MODULE_VERSION("1.0.0");
