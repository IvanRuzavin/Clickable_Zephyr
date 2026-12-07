/*
 * A short tour of Zephyr on Clicker 4:
 *  - 3 threads with different priorities
 *  - a message queue between a producer (buttons) and a consumer
 *  - a kernel timer
 *  - the logging subsystem
 *  - an interactive shell with a custom "tour" command
 *
 * Try at the uart:~$ prompt:
 *   kernel thread list  kernel thread stacks  kernel uptime
 *   device list         gpio get gpioc 8   tour speed 30
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdlib.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>

LOG_MODULE_REGISTER(tour, LOG_LEVEL_INF);

static const struct gpio_dt_spec leds[] = {
	GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios),
	GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led3), gpios),
	GPIO_DT_SPEC_GET(DT_ALIAS(led4), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led5), gpios),
};

static atomic_t chase_ms = ATOMIC_INIT(80);

/* ---- 1. LED chaser thread (low priority) ---- */
static void chaser(void *a, void *b, void *c)
{
	int pos = 0, dir = 1;

	while (1) {
		gpio_pin_set_dt(&leds[pos], 1);
		k_msleep(atomic_get(&chase_ms));
		gpio_pin_set_dt(&leds[pos], 0);
		pos += dir;
		if (pos == 0 || pos == ARRAY_SIZE(leds) - 1) {
			dir = -dir;
		}
	}
}
K_THREAD_DEFINE(chaser_tid, 768, chaser, NULL, NULL, NULL, 10, 0, 0);

/* ---- 2. Buttons -> message queue -> worker thread ---- */
struct button_evt {
	uint16_t code;
	int32_t value;
	int64_t at_ms;
};
K_MSGQ_DEFINE(button_q, sizeof(struct button_evt), 8, 4);

static void on_input(struct input_event *evt, void *user_data)
{
	if (evt->type == INPUT_EV_KEY) {
		struct button_evt e = { evt->code, evt->value, k_uptime_get() };

		k_msgq_put(&button_q, &e, K_NO_WAIT);  /* runs in input thread: never block */
	}
}
INPUT_CALLBACK_DEFINE(NULL, on_input, NULL);

static void worker(void *a, void *b, void *c)
{
	struct button_evt e;

	while (1) {
		k_msgq_get(&button_q, &e, K_FOREVER);
		LOG_INF("button T%u %s at %lld ms", e.code, e.value ? "pressed" : "released",
			e.at_ms);
		if (e.value) {
			atomic_set(&chase_ms, e.code * 20);  /* T1 fast ... T6 slow */
		}
	}
}
K_THREAD_DEFINE(worker_tid, 1024, worker, NULL, NULL, NULL, 5, 0, 0);

/* ---- 3. Kernel timer: heartbeat log every 10 s ---- */
static void heartbeat(struct k_timer *t)
{
	LOG_INF("heartbeat: uptime %lld s, chase %ld ms", k_uptime_get() / 1000,
		atomic_get(&chase_ms));
}
K_TIMER_DEFINE(hb_timer, heartbeat, NULL);

/* ---- 4. Custom shell command: "tour speed <ms>" ---- */
static int cmd_speed(const struct shell *sh, size_t argc, char **argv)
{
	long ms = strtol(argv[1], NULL, 10);

	if (ms < 5 || ms > 2000) {
		shell_error(sh, "use 5..2000 ms");
		return -EINVAL;
	}
	atomic_set(&chase_ms, ms);
	shell_print(sh, "LED chase step set to %ld ms", ms);
	return 0;
}
SHELL_STATIC_SUBCMD_SET_CREATE(tour_cmds,
	SHELL_CMD_ARG(speed, NULL, "Set LED chase step: tour speed <ms>", cmd_speed, 2, 0),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(tour, &tour_cmds, "Zephyr tour demo commands", NULL);

int main(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(leds); i++) {
		gpio_pin_configure_dt(&leds[i], GPIO_OUTPUT_INACTIVE);
	}
	k_thread_name_set(chaser_tid, "led_chaser");
	k_thread_name_set(worker_tid, "button_worker");
	k_timer_start(&hb_timer, K_SECONDS(10), K_SECONDS(10));

	LOG_INF("Zephyr tour on %s. Type 'help' or 'kernel thread list'.", CONFIG_BOARD_TARGET);
	return 0;  /* main thread exits; everything else keeps running */
}
