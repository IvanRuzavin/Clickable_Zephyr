/* Lesson 10: IPS Display 2 Click through Zephyr's display API.
 * The driver (sitronix,st7789v) was selected purely by the devicetree overlay.
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(lesson10, LOG_LEVEL_INF);

#define W 240
#define ROWS 10      /* draw in strips of 10 lines: 240*10*2 = 4.8 KB buffer */

static const struct device *const display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
static const struct gpio_dt_spec backlight =
	GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), backlight_gpios);
static uint16_t strip[W * ROWS];

static uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
	uint16_t c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);

	return (c >> 8) | (c << 8);   /* the panel expects big-endian pixels */
}

static void fill(uint16_t color)
{
	struct display_buffer_descriptor desc = {
		.buf_size = sizeof(strip), .width = W, .height = ROWS, .pitch = W,
	};

	for (size_t i = 0; i < ARRAY_SIZE(strip); i++) {
		strip[i] = color;
	}
	for (int y = 0; y < 240; y += ROWS) {
		display_write(display, 0, y, &desc, strip);
	}
}

int main(void)
{
	struct display_capabilities caps;

	if (!device_is_ready(display)) {
		LOG_ERR("display %s not ready", display->name);
		return 0;
	}
	display_get_capabilities(display, &caps);
	LOG_INF("display %s: %ux%u, pixel formats 0x%x", display->name,
		caps.x_resolution, caps.y_resolution, caps.supported_pixel_formats);

	gpio_pin_configure_dt(&backlight, GPIO_OUTPUT_ACTIVE);
	display_blanking_off(display);

	const uint16_t colors[] = { rgb565(255, 0, 0), rgb565(0, 255, 0), rgb565(0, 0, 255),
				    rgb565(255, 255, 255), rgb565(0, 0, 0) };
	while (1) {
		for (size_t i = 0; i < ARRAY_SIZE(colors); i++) {
			int64_t t0 = k_uptime_get();

			fill(colors[i]);
			LOG_INF("full-screen fill took %lld ms", k_uptime_get() - t0);
			k_msleep(700);
		}
	}
	return 0;
}
