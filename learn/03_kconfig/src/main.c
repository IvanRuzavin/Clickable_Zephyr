/* Lesson 03: Kconfig options become CONFIG_* macros in C. */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>

static const struct gpio_dt_spec leds[] = {
	GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios),
#if defined(CONFIG_APP_USE_ALL_LEDS)          /* bool  -> defined or not */
	GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios),
	GPIO_DT_SPEC_GET(DT_ALIAS(led3), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led4), gpios),
	GPIO_DT_SPEC_GET(DT_ALIAS(led5), gpios),
#endif
};

int main(void)
{
	printk("%s\n", CONFIG_APP_GREETING);          /* string -> "..." literal */
	printk("Blink period %d ms, %d LED(s)\n", CONFIG_APP_BLINK_MS, (int)ARRAY_SIZE(leds));

	/* IS_ENABLED() works in normal C code, so the compiler still checks both branches */
	if (IS_ENABLED(CONFIG_LOG)) {
		printk("Logging subsystem is compiled in\n");
	} else {
		printk("Logging subsystem is NOT compiled in\n");
	}

	for (size_t i = 0; i < ARRAY_SIZE(leds); i++) {
		gpio_pin_configure_dt(&leds[i], GPIO_OUTPUT_INACTIVE);
	}
	while (1) {
		for (size_t i = 0; i < ARRAY_SIZE(leds); i++) {
			gpio_pin_set_dt(&leds[i], 1);
			k_msleep(CONFIG_APP_BLINK_MS);          /* int -> number */
			gpio_pin_set_dt(&leds[i], 0);
		}
	}
	return 0;
}
