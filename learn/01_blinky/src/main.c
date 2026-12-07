/* Lesson 01: the smallest useful Zephyr app. Blinks LED1. */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>

/* "led0" is an alias defined in the board's devicetree (-> LED1 on PC8).
 * GPIO_DT_SPEC_GET reads controller + pin + flags out of the devicetree
 * at COMPILE time: there is no pin number in this file.
 */
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

int main(void)
{
	if (!gpio_is_ready_dt(&led)) {
		printk("LED GPIO controller not ready\n");
		return 0;
	}
	gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);

	printk("Blinky running on %s\n", CONFIG_BOARD);

	while (1) {
		gpio_pin_toggle_dt(&led);
		k_msleep(500);  /* sleep: the CPU goes to the idle thread meanwhile */
	}
	return 0;
}
