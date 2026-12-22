/*
 * Between can.c (mikroSDK names) and can_zephyr.c (Zephyr names): both APIs define can_mode_t,
 * can_set_mode() and can_get_mode(), so no file can include both. SPDX-License-Identifier: Apache-2.0
 */
#ifndef _MIKROSDK_CAN_BRIDGE_H_
#define _MIKROSDK_CAN_BRIDGE_H_

#include "mikrosdk_types.h"

struct can_channel;

struct can_bridge_frame {
	uint32_t id;
	bool extended;
	bool rtr;
	uint8_t len;
	uint8_t data[8];
};

struct can_channel *can_bridge_find(hal_pin_name_t tx_pin);
/* Stop, apply bit rate and mode, start. */
int  can_bridge_start(struct can_channel *ch, uint32_t bitrate, bool loopback, bool listen_only);
void can_bridge_stop(struct can_channel *ch);
int  can_bridge_add_filter(struct can_channel *ch, uint32_t id, uint32_t mask, bool extended);
void can_bridge_clear_filters(struct can_channel *ch);
int  can_bridge_send(struct can_channel *ch, const struct can_bridge_frame *frame);
int  can_bridge_receive(struct can_channel *ch, struct can_bridge_frame *frame);

#endif
