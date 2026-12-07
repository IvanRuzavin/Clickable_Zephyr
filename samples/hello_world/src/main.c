/*
 * Hello world + blinky for Clicker 4: prints to the console and runs
 * a "knight rider" on all 6 LEDs, so you can see it is alive even
 * without a console connected.
 */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(hello, LOG_LEVEL_INF);

static const struct gpio_dt_spec leds[] = {
	GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios),
	GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led3), gpios),
	GPIO_DT_SPEC_GET(DT_ALIAS(led4), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led5), gpios),
};

int main(void)
{
	printk("Hello World! %s @ %u MHz\n", CONFIG_BOARD_TARGET,
	       (unsigned int)(sys_clock_hw_cycles_per_sec() / 1000000U));

	for (size_t i = 0; i < ARRAY_SIZE(leds); i++) {
		if (!gpio_is_ready_dt(&leds[i]) ||
		    gpio_pin_configure_dt(&leds[i], GPIO_OUTPUT_INACTIVE) < 0) {
			LOG_ERR("LED%u not ready", i + 1);
			return 0;
		}
	}

	int pos = 0, dir = 1;
	uint32_t tick = 0;

	while (1) {
		gpio_pin_set_dt(&leds[pos], 1);
		k_msleep(80);
		gpio_pin_set_dt(&leds[pos], 0);
		pos += dir;
		if (pos == 0 || pos == ARRAY_SIZE(leds) - 1) {
			dir = -dir;
		}
		if (++tick % 25 == 0) {
			LOG_INF("alive, uptime %lld ms", k_uptime_get());
		}
	}
	return 0;
}
