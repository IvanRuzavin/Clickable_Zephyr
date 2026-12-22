/*
 * The Zephyr side of mikroSDK can (see can_bridge.h). SPDX-License-Identifier: Apache-2.0
 *
 * The board map says which CAN controller a TX pin belongs to:
 *   MIKROSDK_CAN_MAP(X)  X(<tx pin>, <can node label>)
 */
#include <zephyr/drivers/can.h>
#include <zephyr/kernel.h>
#include "can_bridge.h"
#include "mikrosdk_internal.h"

#ifndef MIKROSDK_CAN_MAP
#define MIKROSDK_CAN_MAP(X)
#endif

#define RX_QUEUE_LEN 8
#define MAX_FILTERS  4   /* a 16-bit ID list of mikroSDK holds four identifiers */
#define TIMEOUT      K_MSEC(100)

static const struct mikrosdk_dev_map can_map[] = { MIKROSDK_CAN_MAP(MIKROSDK_MAP_ENTRY) };

struct can_channel {
	const struct device *dev;
	struct k_msgq rx;
	struct can_frame rx_buf[RX_QUEUE_LEN];
	int filters[MAX_FILTERS];
	uint8_t n_filters;
	bool running;
};
static struct can_channel channels[MAX(ARRAY_SIZE(can_map), 1)];

struct can_channel *can_bridge_find(hal_pin_name_t tx_pin)
{
	for (size_t i = 0; i < ARRAY_SIZE(can_map); i++) {
		struct can_channel *ch = &channels[i];

		if (can_map[i].key != tx_pin || !device_is_ready(can_map[i].dev)) {
			continue;
		}
		if (ch->dev == NULL) {
			ch->dev = can_map[i].dev;
			k_msgq_init(&ch->rx, (char *)ch->rx_buf, sizeof(ch->rx_buf[0]),
				    RX_QUEUE_LEN);
		}
		return ch;
	}
	return NULL;
}

int can_bridge_start(struct can_channel *ch, uint32_t bitrate, bool loopback, bool listen_only)
{
	int err;

	can_bridge_stop(ch);
	err = can_set_bitrate(ch->dev, bitrate);
	if (err == 0) {
		err = can_set_mode(ch->dev, (loopback ? CAN_MODE_LOOPBACK : 0) |
					    (listen_only ? CAN_MODE_LISTENONLY : 0));
	}
	if (err == 0) {
		err = can_start(ch->dev);
	}
	ch->running = err == 0;
	return err;
}

void can_bridge_stop(struct can_channel *ch)
{
	if (ch->running) {
		(void)can_stop(ch->dev);
		ch->running = false;
	}
}

int can_bridge_add_filter(struct can_channel *ch, uint32_t id, uint32_t mask, bool extended)
{
	struct can_filter filter = {
		.id = id,
		.mask = mask,
		.flags = extended ? CAN_FILTER_IDE : 0,
	};
	int handle;

	if (ch->n_filters == MAX_FILTERS) {
		return -ENOSPC;
	}
	handle = can_add_rx_filter_msgq(ch->dev, &ch->rx, &filter);
	if (handle < 0) {
		return handle;
	}
	ch->filters[ch->n_filters++] = handle;
	return 0;
}

void can_bridge_clear_filters(struct can_channel *ch)
{
	while (ch->n_filters > 0) {
		can_remove_rx_filter(ch->dev, ch->filters[--ch->n_filters]);
	}
	k_msgq_purge(&ch->rx);
}

int can_bridge_send(struct can_channel *ch, const struct can_bridge_frame *frame)
{
	struct can_frame out = {
		.id = frame->id,
		.dlc = frame->len,
		.flags = (frame->extended ? CAN_FRAME_IDE : 0) | (frame->rtr ? CAN_FRAME_RTR : 0),
	};

	memcpy(out.data, frame->data, sizeof(frame->data));
	/* No callback: returns when the frame was acknowledged or failed. */
	return can_send(ch->dev, &out, TIMEOUT, NULL, NULL);
}

int can_bridge_receive(struct can_channel *ch, struct can_bridge_frame *frame)
{
	struct can_frame in;
	int err = k_msgq_get(&ch->rx, &in, TIMEOUT);

	if (err != 0) {
		return err;
	}
	frame->id = in.id;
	frame->extended = (in.flags & CAN_FRAME_IDE) != 0;
	frame->rtr = (in.flags & CAN_FRAME_RTR) != 0;
	frame->len = MIN(can_dlc_to_bytes(in.dlc), sizeof(frame->data));
	memcpy(frame->data, in.data, sizeof(frame->data));
	return 0;
}
