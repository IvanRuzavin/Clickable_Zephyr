/* Lesson 06: threads talking to each other.
 *
 *  buttons (ISR) --k_msgq--> consumer thread --sets--> LED pattern
 *                                   |
 *  "stats" thread --k_sem (every 5 presses)--> prints statistics
 *  both threads print through a k_mutex-protected helper
 */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>

static const struct gpio_dt_spec buttons[] = {
	GPIO_DT_SPEC_GET(DT_NODELABEL(button_1), gpios),
	GPIO_DT_SPEC_GET(DT_NODELABEL(button_2), gpios),
	GPIO_DT_SPEC_GET(DT_NODELABEL(button_3), gpios),
};
static const struct gpio_dt_spec leds[] = {
	GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios),
	GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios),
};

struct press {
	uint8_t button;
	uint32_t at_ms;
};

K_MSGQ_DEFINE(press_q, sizeof(struct press), 16, 4);   /* 16 messages deep */
K_SEM_DEFINE(stats_sem, 0, 1);                          /* starts "empty" */
K_MUTEX_DEFINE(print_lock);

static uint32_t presses[ARRAY_SIZE(buttons)];
static struct gpio_callback cbs[ARRAY_SIZE(buttons)];

static void safe_print(const char *who, const char *msg, int a, int b)
{
	k_mutex_lock(&print_lock, K_FOREVER);   /* only one thread prints at a time */
	printk("[%-8s] %s %d %d\n", who, msg, a, b);
	k_mutex_unlock(&print_lock);
}

static void button_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	struct press p = { .button = cb - cbs, .at_ms = k_uptime_get_32() };

	/* K_NO_WAIT: an ISR must never block. If the queue is full, the press is dropped. */
	k_msgq_put(&press_q, &p, K_NO_WAIT);
}

static void consumer(void *a, void *b, void *c)
{
	struct press p;
	uint32_t total = 0;

	while (1) {
		k_msgq_get(&press_q, &p, K_FOREVER);   /* sleeps until a message arrives */
		presses[p.button]++;
		gpio_pin_toggle_dt(&leds[p.button]);
		safe_print("consumer", "button/time_ms", p.button + 1, p.at_ms);
		if (++total % 5 == 0) {
			k_sem_give(&stats_sem);        /* wake the stats thread */
		}
	}
}
K_THREAD_DEFINE(consumer_tid, 1024, consumer, NULL, NULL, NULL, 5, 0, 0);

static void stats(void *a, void *b, void *c)
{
	while (1) {
		k_sem_take(&stats_sem, K_FOREVER);     /* sleeps until consumer gives */
		for (size_t i = 0; i < ARRAY_SIZE(presses); i++) {
			safe_print("stats", "button/presses", i + 1, presses[i]);
		}
	}
}
K_THREAD_DEFINE(stats_tid, 1024, stats, NULL, NULL, NULL, 8, 0, 0);

int main(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(buttons); i++) {
		gpio_pin_configure_dt(&leds[i], GPIO_OUTPUT_INACTIVE);
		gpio_pin_configure_dt(&buttons[i], GPIO_INPUT);
		gpio_init_callback(&cbs[i], button_isr, BIT(buttons[i].pin));
		gpio_add_callback(buttons[i].port, &cbs[i]);
		gpio_pin_interrupt_configure_dt(&buttons[i], GPIO_INT_EDGE_TO_ACTIVE);
	}
	printk("Press T1, T2, T3. Statistics every 5 presses.\n");
	return 0;
}
