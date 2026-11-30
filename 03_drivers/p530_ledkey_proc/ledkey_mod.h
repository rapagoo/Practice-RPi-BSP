#ifndef __LEDKEY_MOD_H__
#define __LEDKEY_MOD_H__

#define NUM_LEDS 8

int ledkey_init(void);
void ledkey_deinit(void);
void led_write_val(unsigned char);
unsigned char key_read_val(void);
int key_irq_init(void);
void key_irq_deinit(void);

#endif
