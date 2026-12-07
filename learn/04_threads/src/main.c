/* Lesson 04: threads and priorities.
 * Three threads blink three LEDs at different rates, completely independently.
 * Lower number = higher priority. Negative = cooperative (never preempted).
 */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>

static const struct gpio_dt_spec led1 = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec led2 = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static const struct gpio_dt_spec led3 = GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);

static void blinker(void *p1, void *p2, void *p3)
{
	const struct gpio_dt_spec *led = p1;
	int period_ms = (int)(intptr_t)p2;
	bool busy = (bool)(intptr_t)p3;

	gpio_pin_configure_dt(led, GPIO_OUTPUT_INACTIVE);
	printk("thread '%s' started, priority %d\n", k_thread_name_get(k_current_get()),
	       k_thread_priority_get(k_current_get()));

	while (1) {
		gpio_pin_toggle_dt(led);
		if (busy) {
			k_busy_wait(period_ms * 1000);  /* burns CPU, never gives it away */
		} else {
			k_msleep(period_ms);            /* gives the CPU to other threads */
		}
	}
}

/* K_THREAD_DEFINE(name, stack size, entry, p1, p2, p3, priority, options, start delay ms)
 * Threads defined like this are created and started automatically at boot. */
K_THREAD_DEFINE(fast, 512, blinker, &led1, (void *)100, (void *)IS_ENABLED(CONFIG_APP_STARVE),
		5, 0, 0);
K_THREAD_DEFINE(medium, 512, blinker, &led2, (void *)300, NULL, 7, 0, 0);
K_THREAD_DEFINE(slow, 512, blinker, &led3, (void *)1000, NULL, 9, 0, 0);

int main(void)
{
	k_thread_name_set(fast, "fast");
	k_thread_name_set(medium, "medium");
	k_thread_name_set(slow, "slow");

	/* main() is just another thread (priority 0). Returning from main is fine:
	 * the other threads keep running. */
	printk("main: done, returning\n");
	return 0;
}
