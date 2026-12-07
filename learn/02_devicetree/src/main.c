/* Lesson 02: reading the devicetree from C. */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/devicetree.h>

#define USER_NODE DT_PATH(zephyr_user)

/* Properties of /zephyr,user become compile-time constants */
#define BLINK_MS DT_PROP(USER_NODE, blink_ms)
#define GREETING DT_PROP(USER_NODE, greeting)

/* An array of GPIOs from one property: DT_FOREACH_PROP_ELEM_SEP expands
 * GPIO_DT_SPEC_GET_BY_IDX once per element. */
static const struct gpio_dt_spec chase[] = {
	DT_FOREACH_PROP_ELEM_SEP(USER_NODE, chase_gpios, GPIO_DT_SPEC_GET_BY_IDX, (,))
};
static const struct gpio_dt_spec heartbeat = GPIO_DT_SPEC_GET(DT_ALIAS(heartbeat_led), gpios);

/* Walk every child of the board's "leds" node and print its label */
#define PRINT_LED(node) printk("  %-6s -> %s pin %d\n", DT_PROP(node, label), \
			       DT_NODE_FULL_NAME(DT_GPIO_CTLR(node, gpios)), \
			       DT_GPIO_PIN(node, gpios));

int main(void)
{
	printk("\n%s\n", GREETING);
	printk("Board       : %s\n", CONFIG_BOARD_TARGET);
	printk("CPU clock   : %d Hz\n", DT_PROP(DT_NODELABEL(rcc), clock_frequency));
	printk("Console     : %s @ %d baud\n", DT_NODE_FULL_NAME(DT_CHOSEN(zephyr_console)),
	       DT_PROP(DT_CHOSEN(zephyr_console), current_speed));
	printk("LEDs on this board:\n");
	DT_FOREACH_CHILD(DT_PATH(leds), PRINT_LED)

	for (size_t i = 0; i < ARRAY_SIZE(chase); i++) {
		gpio_pin_configure_dt(&chase[i], GPIO_OUTPUT_INACTIVE);
	}
	gpio_pin_configure_dt(&heartbeat, GPIO_OUTPUT_INACTIVE);

	for (size_t i = 0;; i = (i + 1) % ARRAY_SIZE(chase)) {
		gpio_pin_set_dt(&chase[i], 1);
		gpio_pin_toggle_dt(&heartbeat);
		k_msleep(BLINK_MS);
		gpio_pin_set_dt(&chase[i], 0);
	}
	return 0;
}
