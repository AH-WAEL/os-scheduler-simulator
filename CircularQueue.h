#ifndef CIRCULAR_QUEUE_H
#define CIRCULAR_QUEUE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    void *array;
    int front;
    int rear;
    int size;
    int capacity;
    size_t element_size;
} circular_queue;

circular_queue *createQueue(int capacity, size_t element_size) {
    circular_queue *queue = malloc(sizeof(circular_queue));
    queue->capacity = capacity;
    queue->front = queue->size = 0;
    queue->rear = capacity - 1;
    queue->element_size = element_size;
    queue->array = malloc(queue->capacity * element_size);
    return queue;
}

int isFull(circular_queue *queue) {
    return (queue->size == queue->capacity);
}

int isEmpty(circular_queue *queue) {
    return (queue->size == 0);
}

void enqueue(circular_queue *queue, const void *item) {
    if (isFull(queue)) {
        queue->capacity *= 2;
        queue->array = realloc(queue->array, queue->capacity * queue->element_size);
    }
    queue->rear = (queue->rear + 1) % queue->capacity;
    memcpy((char*)queue->array + queue->rear * queue->element_size, item, queue->element_size);
    queue->size++;
}

void dequeue(circular_queue *queue, void *item) {
    if (isEmpty(queue)) {
        printf("Queue is empty\n");
        exit(EXIT_FAILURE);
    }
    memcpy(item, (char*)queue->array + queue->front * queue->element_size, queue->element_size);
    queue->front = (queue->front + 1) % queue->capacity;
    queue->size--;
}

void peek(circular_queue *queue, void *item) {
    if (isEmpty(queue)) {
        printf("Queue is empty\n");
        exit(EXIT_FAILURE);
    }
    memcpy(item, (char*)queue->array + queue->front * queue->element_size, queue->element_size);
}

void freeQueue(circular_queue *queue) {
    free(queue->array);
    free(queue);
}

#endif
