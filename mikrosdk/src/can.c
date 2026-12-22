/*
 * mikroSDK can on Zephyr CAN: the mikroSDK side (see can_bridge.h).
 * SPDX-License-Identifier: Apache-2.0
 */
#include "drv_can.h"
#include "can_bridge.h"

#define CH(obj) ((struct can_channel *)(obj)->handle)

#define STD_ID_MASK 0x7FFU
#define EXT_ID_MASK 0x1FFFFFFFU

void can_configure_default(can_config_t *config)
{
	if (config) {
		*config = (can_config_t){
			.tx_pin = HAL_PIN_NC,
			.rx_pin = HAL_PIN_NC,
			.mode = CAN_MODE_NORMAL,
			.frequency = 500000,
		};
	}
}

void can_filter_configure_default(can_filter_config_t *filter_config)
{
	if (filter_config) {
		/* All zero: 16-bit mask filter, disabled. */
		*filter_config = (can_filter_config_t){ .can_filter_enable = CAN_FILTER_DISABLE };
	}
}

err_t can_open(can_t *obj, can_config_t *config)
{
	obj->config = *config;
	obj->handle = (handle_t)can_bridge_find(config->tx_pin);
	return obj->handle ? CAN_SUCCESS : CAN_ERROR;
}

/* Bit rate and mode of obj->config to the controller. */
static err_t apply(can_t *obj)
{
	bool loopback = false;
	bool listen_only = false;

	if (!obj->handle) {
		return CAN_ERROR;
	}
	switch (obj->config.mode) {
	case CAN_MODE_NORMAL:
	case CAN_MODE_LISTENALL:
		break;
	case CAN_MODE_LOOPBACK:
		loopback = true;
		break;
	case CAN_MODE_LOOPBACK_SILENT:
		loopback = true;
		listen_only = true;
		break;
	case CAN_MODE_SILENT:
	case CAN_MODE_LISTENONLY:
		listen_only = true;
		break;
	default:
		can_bridge_stop(CH(obj));
		return CAN_SUCCESS;
	}
	return can_bridge_start(CH(obj), obj->config.frequency, loopback, listen_only) ? CAN_ERROR
										       : CAN_SUCCESS;
}

err_t can_init(can_t *obj) { return apply(obj); }

/* An id with bits above the 11 of a standard one is an extended id, as in mikroSDK. */
static int add_filter(can_t *obj, uint32_t id, uint32_t mask)
{
	bool extended = (id & EXT_ID_MASK) > STD_ID_MASK;
	uint32_t valid = extended ? EXT_ID_MASK : STD_ID_MASK;

	return can_bridge_add_filter(CH(obj), id & valid, mask & valid, extended);
}

err_t can_set_filter(can_t *obj, can_filter_config_t *filter_config)
{
	const can_filter_config_t *f = filter_config;
	bool list = f->can_filter_mode == CAN_FILTER_MODE_IDLIST;
	int err;

	if (!obj->handle) {
		return CAN_ERROR;
	}
	obj->filter_config = *f;
	can_bridge_clear_filters(CH(obj));
	if (f->can_filter_enable != CAN_FILTER_ENABLE) {
		return CAN_SUCCESS;
	}
	if (f->can_filter_scale == CAN_FILTER_SCALE_32BIT) {
		err = add_filter(obj, f->can_filter_id, list ? EXT_ID_MASK : f->can_filter_mask_id);
		if (list && err == 0) {
			err = add_filter(obj, f->can_filter_mask_id, EXT_ID_MASK);
		}
	} else {
		/* Two filters of a 16-bit id + mask, or four 16-bit ids. */
		err = add_filter(obj, f->can_filter_id_low,
				 list ? EXT_ID_MASK : f->can_filter_mask_id_low);
		if (err == 0) {
			err = add_filter(obj, f->can_filter_id_high,
					 list ? EXT_ID_MASK : f->can_filter_mask_id_high);
		}
		if (list && err == 0) {
			err = add_filter(obj, f->can_filter_mask_id_low, EXT_ID_MASK);
		}
		if (list && err == 0) {
			err = add_filter(obj, f->can_filter_mask_id_high, EXT_ID_MASK);
		}
	}
	return err ? CAN_ERROR : CAN_SUCCESS;
}

err_t can_set_frequency(can_t *obj, uint32_t frequency)
{
	uint32_t previous = obj->config.frequency;

	obj->config.frequency = frequency;
	if (apply(obj) != CAN_SUCCESS) {
		obj->config.frequency = previous;
		return CAN_ERROR;
	}
	return CAN_SUCCESS;
}

err_t can_get_frequency(can_t *obj)
{
	return obj->handle ? (err_t)obj->config.frequency : CAN_ERROR;
}

err_t can_set_mode(can_t *obj, can_mode_t mode)
{
	can_mode_t previous = obj->config.mode;

	obj->config.mode = mode;
	if (apply(obj) != CAN_SUCCESS) {
		obj->config.mode = previous;
		return CAN_ERROR;
	}
	return CAN_SUCCESS;
}

err_t can_get_mode(can_t *obj) { return obj->handle ? (err_t)obj->config.mode : CAN_ERROR; }

err_t can_transmit(can_t *obj, can_transmit_message_struct *transmit_message)
{
	const can_message_t *m = &transmit_message->message;
	struct can_bridge_frame frame = {
		.extended = m->frame_format == CAN_FRAME_FORMAT_EXTENDED_29BITS,
		.rtr = m->frame_type == CAN_FRAME_TYPE_RTR,
		.len = m->data_len,
	};

	if (!obj->handle || m->data_len > sizeof(frame.data)) {
		return CAN_ERROR;
	}
	frame.id = frame.extended ? (m->id & EXT_ID_MASK) : (m->std_id & STD_ID_MASK);
	memcpy(frame.data, m->message_data, sizeof(frame.data));
	return can_bridge_send(CH(obj), &frame) ? CAN_ERROR : CAN_SUCCESS;
}

/* can_transmit() waits for its frame, so there is never one left to abort. */
void can_transmission_stop(can_t *obj) { (void)obj; }

err_t can_receive(can_t *obj, can_receive_message_struct *receive_message)
{
	can_message_t *m = &receive_message->message;
	struct can_bridge_frame frame;

	if (!obj->handle || can_bridge_receive(CH(obj), &frame) != 0) {
		return CAN_ERROR;
	}
	m->id = frame.id;
	m->frame_format = frame.extended ? CAN_FRAME_FORMAT_EXTENDED_29BITS
					 : CAN_FRAME_FORMAT_STANDARD_11BITS;
	m->frame_type = frame.rtr ? CAN_FRAME_TYPE_RTR : CAN_FRAME_TYPE_DATA;
	m->data_len = frame.len;
	memcpy(m->message_data, frame.data, sizeof(m->message_data));
	return CAN_SUCCESS;
}

err_t can_close(can_t *obj)
{
	if (!obj->handle) {
		return CAN_ERROR;
	}
	can_bridge_clear_filters(CH(obj));
	can_bridge_stop(CH(obj));
	obj->handle = 0;
	return CAN_SUCCESS;
}
