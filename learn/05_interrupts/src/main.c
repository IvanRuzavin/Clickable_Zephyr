/* Lesson 05: GPIO interrupts and deferring work out of the ISR.
 *
 *   button edge --> ISR (button_isr)          : must be FAST, cannot sleep
 *                     |  k_work_submit()
 *                     v
 *               system work queue thread      : may sleep, log, use mutexes
 *                     (button_work_handler)
 */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(lesson05, LOG_LEVEL_DBG);

static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios); /* T1 */
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static struct gpio_callback button_cb;
static atomic_t isr_count;

static void button_work_handler(struct k_work *work)
{
	/* Runs in a normal thread: logging and sleeping are allowed here. */
	int raw = gpio_pin_get_raw(button.port, button.pin);

	gpio_pin_toggle_dt(&led);
	LOG_INF("button T1 event #%ld, raw pin level now %d", atomic_get(&isr_count), raw);
}
static K_WORK_DEFINE(button_work, button_work_handler);

static void button_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	/* Interrupt context: no sleeping, no blocking, keep it short. */
	atomic_inc(&isr_count);
	k_work_submit(&button_work);
}

int main(void)
{
	gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&button, GPIO_INPUT);

	LOG_INF("T1 idle raw level = %d (this tells us the button's polarity)",
		gpio_pin_get_raw(button.port, button.pin));

	gpio_init_callback(&button_cb, button_isr, BIT(button.pin));
	gpio_add_callback(button.port, &button_cb);
	gpio_pin_interrupt_configure_dt(&button, GPIO_INT_EDGE_TO_ACTIVE);

	LOG_INF("Press T1. Each press toggles LED1.");
	return 0;
}
