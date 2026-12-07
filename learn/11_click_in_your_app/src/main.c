/* Lesson 11: a MIKROE click library inside a normal multi-threaded Zephyr app.
 *  - display thread : uses the mikroSDK ipsdisplay2 API (same calls as in NECTO)
 *  - led thread     : Zephyr GPIO API, runs at the same time
 *  - buttons        : T1..T3 change the screen colour through a message queue
 * Because Delay_ms() maps to k_msleep(), the click library does not block the CPU.
 */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

#include "board.h"          /* mikroSDK: MIKROBUS_1 pin mapping */
#include "ipsdisplay2.h"    /* the click library */

LOG_MODULE_REGISTER(lesson11, LOG_LEVEL_INF);

K_MSGQ_DEFINE(color_q, sizeof(uint16_t), 4, 2);

/* ---------- display thread: mikroSDK world ---------- */
static void display_thread(void *a, void *b, void *c)
{
	static ipsdisplay2_t disp;
	ipsdisplay2_cfg_t cfg;
	uint16_t color = IPSDISPLAY2_COLOR_BLUE;

	ipsdisplay2_cfg_setup(&cfg);
	IPSDISPLAY2_MAP_MIKROBUS(cfg, MIKROBUS_1);
	if (ipsdisplay2_init(&disp, &cfg) != 0 || ipsdisplay2_default_cfg(&disp) != 0) {
		LOG_ERR("display init failed");
		return;
	}
	LOG_INF("display ready, press T1/T2/T3");

	while (1) {
		ipsdisplay2_point_t pt = { .x = 30, .y = 110 };
		int64_t t0 = k_uptime_get();

		ipsdisplay2_fill_screen(&disp, color);
		ipsdisplay2_write_string(&disp, pt, "Zephyr + mikroSDK", IPSDISPLAY2_COLOR_WHITE);
		LOG_INF("redraw took %lld ms", k_uptime_get() - t0);

		k_msgq_get(&color_q, &color, K_FOREVER);   /* wait for a button */
	}
}
K_THREAD_DEFINE(display_tid, 2048, display_thread, NULL, NULL, NULL, 7, 0, 0);

/* ---------- led thread: Zephyr world ---------- */
static void led_thread(void *a, void *b, void *c)
{
	const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led5), gpios);

	gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	while (1) {
		gpio_pin_toggle_dt(&led);   /* keeps blinking even while the screen redraws */
		k_msleep(100);
	}
}
K_THREAD_DEFINE(led_tid, 512, led_thread, NULL, NULL, NULL, 5, 0, 0);

/* ---------- buttons ---------- */
static const struct gpio_dt_spec btn[] = {
	GPIO_DT_SPEC_GET(DT_NODELABEL(button_1), gpios),
	GPIO_DT_SPEC_GET(DT_NODELABEL(button_2), gpios),
	GPIO_DT_SPEC_GET(DT_NODELABEL(button_3), gpios),
};
static const uint16_t btn_color[] = { IPSDISPLAY2_COLOR_RED, IPSDISPLAY2_COLOR_LIME,
				      IPSDISPLAY2_COLOR_BLUE };
static struct gpio_callback cbs[ARRAY_SIZE(btn)];

static void btn_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	k_msgq_put(&color_q, &btn_color[cb - cbs], K_NO_WAIT);
}

int main(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(btn); i++) {
		gpio_pin_configure_dt(&btn[i], GPIO_INPUT);
		gpio_init_callback(&cbs[i], btn_isr, BIT(btn[i].pin));
		gpio_add_callback(btn[i].port, &cbs[i]);
		gpio_pin_interrupt_configure_dt(&btn[i], GPIO_INT_EDGE_TO_ACTIVE);
	}
	k_thread_name_set(display_tid, "display");
	k_thread_name_set(led_tid, "led");
	return 0;
}
