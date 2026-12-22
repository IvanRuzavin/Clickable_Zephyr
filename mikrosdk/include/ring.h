/* mikroSDK 2.0 byte ring buffer (platform/ring). SPDX-License-Identifier: Apache-2.0 */
#ifndef _RING_H_
#define _RING_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	uint8_t *buffer;
	size_t capacity;
	volatile size_t size;
	volatile size_t head;   /* next byte to pop */
	volatile size_t tail;   /* next free place */
} ring_buf8_t;

static inline bool ring_buf8_is_empty(ring_buf8_t *ring) { return ring->size == 0; }
static inline bool ring_buf8_is_full(ring_buf8_t *ring) { return ring->size == ring->capacity; }
static inline size_t ring_buf8_size(ring_buf8_t *ring) { return ring->size; }

static inline void ring_buf8_clear(ring_buf8_t *ring)
{
	ring->size = 0;
	ring->head = 0;
	ring->tail = 0;
}

static inline void ring_buf8_init(ring_buf8_t *ring, uint8_t *buf, size_t capacity)
{
	ring->buffer = buf;
	ring->capacity = capacity;
	ring_buf8_clear(ring);
}

static inline bool ring_buf8_push(ring_buf8_t *ring, uint8_t data)
{
	if (ring_buf8_is_full(ring)) {
		return false;
	}
	ring->buffer[ring->tail] = data;
	ring->tail = (ring->tail + 1U) % ring->capacity;
	ring->size = ring->size + 1U;
	return true;
}

static inline uint8_t ring_buf8_pop(ring_buf8_t *ring)
{
	uint8_t data;

	if (ring_buf8_is_empty(ring)) {
		return 0;
	}
	data = ring->buffer[ring->head];
	ring->head = (ring->head + 1U) % ring->capacity;
	ring->size = ring->size - 1U;
	return data;
}

#ifdef __cplusplus
}
#endif
#endif /* _RING_H_ */
