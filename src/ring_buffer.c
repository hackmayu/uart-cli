#include "ring_buffer.h"

/*
 * head and tail count freely and wrap at 256. Because RB_SIZE is a power of
 * two, (head - tail) is always the fill level, so all RB_SIZE slots are usable.
 * Both are single bytes, so an 8-bit CPU reads and writes them atomically.
 */

void rb_init(ring_buffer_t *rb)
{
    rb->head = 0;
    rb->tail = 0;
}

uint8_t rb_count(const ring_buffer_t *rb)
{
    return (uint8_t)(rb->head - rb->tail);
}

bool rb_put(ring_buffer_t *rb, uint8_t byte)
{
    uint8_t head = rb->head;

    if ((uint8_t)(head - rb->tail) >= RB_SIZE) {
        return false;
    }
    rb->data[head & RB_MASK] = byte;
    rb->head = (uint8_t)(head + 1u); /* publish only after the data is stored */
    return true;
}

bool rb_get(ring_buffer_t *rb, uint8_t *byte)
{
    uint8_t tail = rb->tail;

    if (rb->head == tail) {
        return false;
    }
    *byte = rb->data[tail & RB_MASK];
    rb->tail = (uint8_t)(tail + 1u);
    return true;
}
