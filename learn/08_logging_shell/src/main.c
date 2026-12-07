/* Lesson 08: logging + your own shell commands.
 * At the uart:~$ prompt try:
 *   led on 3 / led off 3 / led toggle 6
 *   log enable dbg lesson08      (show debug messages of this module)
 *   log disable lesson08         (silence it)
 *   kernel thread list / kernel thread stacks / device list
 */
#include <stdlib.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>

LOG_MODULE_REGISTER(lesson08, LOG_LEVEL_DBG);

static const struct gpio_dt_spec leds[] = {
	GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios),
	GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led3), gpios),
	GPIO_DT_SPEC_GET(DT_ALIAS(led4), gpios), GPIO_DT_SPEC_GET(DT_ALIAS(led5), gpios),
};

static int parse_led(const struct shell *sh, const char *arg)
{
	int n = atoi(arg);

	if (n < 1 || n > (int)ARRAY_SIZE(leds)) {
		shell_error(sh, "LED number must be 1..%d", (int)ARRAY_SIZE(leds));
		return -1;
	}
	return n - 1;
}

static int cmd_led_on(const struct shell *sh, size_t argc, char **argv)
{
	int i = parse_led(sh, argv[1]);

	if (i < 0) {
		return -EINVAL;
	}
	gpio_pin_set_dt(&leds[i], 1);
	LOG_DBG("LED%d on (debug message)", i + 1);
	return 0;
}

static int cmd_led_off(const struct shell *sh, size_t argc, char **argv)
{
	int i = parse_led(sh, argv[1]);

	if (i < 0) {
		return -EINVAL;
	}
	gpio_pin_set_dt(&leds[i], 0);
	LOG_DBG("LED%d off (debug message)", i + 1);
	return 0;
}

static int cmd_led_toggle(const struct shell *sh, size_t argc, char **argv)
{
	int i = parse_led(sh, argv[1]);

	if (i < 0) {
		return -EINVAL;
	}
	gpio_pin_toggle_dt(&leds[i]);
	shell_print(sh, "LED%d toggled", i + 1);
	return 0;
}

/* "led" command with three sub-commands, each taking exactly 1 argument */
SHELL_STATIC_SUBCMD_SET_CREATE(led_cmds,
	SHELL_CMD_ARG(on, NULL, "Turn LED on: led on <1-6>", cmd_led_on, 2, 0),
	SHELL_CMD_ARG(off, NULL, "Turn LED off: led off <1-6>", cmd_led_off, 2, 0),
	SHELL_CMD_ARG(toggle, NULL, "Toggle LED: led toggle <1-6>", cmd_led_toggle, 2, 0),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(led, &led_cmds, "Control the Clicker 4 LEDs", NULL);

int main(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(leds); i++) {
		gpio_pin_configure_dt(&leds[i], GPIO_OUTPUT_INACTIVE);
	}
	LOG_ERR("this is an error message");
	LOG_WRN("this is a warning");
	LOG_INF("this is information");
	LOG_DBG("this is a debug message");
	LOG_HEXDUMP_INF("ABCDEF", 6, "hexdump of 6 bytes:");
	return 0;
}
