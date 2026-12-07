/* Lesson 07: time in Zephyr.
 *  - k_timer: callback runs in INTERRUPT context at a fixed period
 *  - k_work_delayable: "run this in a thread, N ms from now" (debounce!)
 *  - uptime vs hardware cycles
 */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec led2 = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);
static struct gpio_callback button_cb;
static uint32_t debounced_presses, raw_edges;

/* 1) Periodic timer: toggles LED1 every 250 ms from the timer interrupt */
static void tick(struct k_timer *t)
{
	gpio_pin_toggle_dt(&led);
}
K_TIMER_DEFINE(blink_timer, tick, NULL);

/* 2) Debounce: every edge (re)starts a 30 ms countdown; only the last one fires */
static void debounced(struct k_work *work)
{
	if (gpio_pin_get_dt(&button) == 1) {
		debounced_presses++;
		gpio_pin_toggle_dt(&led2);
		printk("press #%u (raw edges so far: %u)\n", debounced_presses, raw_edges);
	}
}
static K_WORK_DELAYABLE_DEFINE(debounce_work, debounced);

static void button_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	raw_edges++;
	k_work_reschedule(&debounce_work, K_MSEC(30));
}

int main(void)
{
	gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&led2, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&button, GPIO_INPUT);
	gpio_init_callback(&button_cb, button_isr, BIT(button.pin));
	gpio_add_callback(button.port, &button_cb);
	gpio_pin_interrupt_configure_dt(&button, GPIO_INT_EDGE_BOTH);

	k_timer_start(&blink_timer, K_MSEC(250), K_MSEC(250));

	/* 3) Measuring time */
	printk("ticks per second  : %d\n", CONFIG_SYS_CLOCK_TICKS_PER_SEC);
	printk("cycles per second : %u\n", sys_clock_hw_cycles_per_sec());

	uint32_t c0 = k_cycle_get_32();
	k_busy_wait(1000);
	uint32_t c1 = k_cycle_get_32();
	printk("k_busy_wait(1000) took %u cycles = %u us\n", c1 - c0,
	       (uint32_t)k_cyc_to_us_floor32(c1 - c0));

	while (1) {
		k_sleep(K_SECONDS(5));
		printk("uptime %lld ms, timer fired %u times\n", k_uptime_get(),
		       k_timer_status_get(&blink_timer));
	}
	return 0;
}
