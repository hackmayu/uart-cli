/* Lock-free byte queue for one producer and one consumer (ISR <-> main loop). */
#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <stdbool.h>
#include <stdint.h>

#define RB_SIZE 64u /* must be a power of two, at most 128 */
#define RB_MASK (RB_SIZE - 1u)

typedef struct {
    volatile uint8_t head; /* written only by the producer */
    volatile uint8_t tail; /* written only by the consumer */
    volatile uint8_t data[RB_SIZE];
} ring_buffer_t;

void rb_init(ring_buffer_t *rb);
bool rb_put(ring_buffer_t *rb, uint8_t byte);  /* false if full  */
bool rb_get(ring_buffer_t *rb, uint8_t *byte); /* false if empty */
uint8_t rb_count(const ring_buffer_t *rb);

#endif
