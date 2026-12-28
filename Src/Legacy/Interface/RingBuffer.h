#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t *buffer;
    uint16_t size;
    uint16_t head;
    uint16_t tail;
} RingBuffer;

static inline void RingBuffer_Init(RingBuffer *self, uint8_t *buffer, uint16_t size) {
    self->buffer = buffer;
    self->size = size;
    self->head = 0;
    self->tail = 0;
}

static inline bool RingBuffer_IsEmpty(const RingBuffer *self) {
    return self->head == self->tail;
}

static inline bool RingBuffer_IsFull(const RingBuffer *self) {
    return (uint16_t) ((self->head + 1U) % self->size) == self->tail;
}

static inline bool RingBuffer_Push(RingBuffer *self, uint8_t byte) {
    if (RingBuffer_IsFull(self)) {
        return false;
    }
    self->buffer[self->head] = byte;
    self->head = (uint16_t) ((self->head + 1U) % self->size);
    return true;
}

static inline bool RingBuffer_Pop(RingBuffer *self, uint8_t *byte) {
    if (RingBuffer_IsEmpty(self)) {
        return false;
    }
    *byte = self->buffer[self->tail];
    self->tail = (uint16_t) ((self->tail + 1U) % self->size);
    return true;
}

#endif /* RING_BUFFER_H */
