#ifndef __COMP_PRIORITY_QUEUE_H
#define __COMP_PRIORITY_QUEUE_H

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief  Struct used to represent one element
 *         in a priority queue.
 */
typedef struct CompPriorityNode {
  void *data;
  int priority;
  struct CompPriorityNode *next;
} CompPriorityNode;

/**
 * @brief  Struct used to represent a collection of elements
 *         arranged based on their priority value.
 */
typedef struct CompPriorityQueue {
  CompPriorityNode *head;
  size_t size;
  int length;
  int (*compare)(void *a, void *b); // Custom comparison function pointer
} CompPriorityQueue;

/**
 * @brief  Creates and returns a new priority queue
 *         with node data of size SIZE.
 *
 * @param  SIZE size of the node data.
 * @param  COMPARE a custom comparison function for priority and tie-breaking.
 */
CompPriorityQueue* newCompPriorityQueue(size_t size, int (*compare)(void *a, void *b)) {
  CompPriorityQueue *priorityQueue = (CompPriorityQueue *)malloc(sizeof(CompPriorityQueue));
  priorityQueue->head = NULL;
  priorityQueue->size = size;
  priorityQueue->length = 0;
  priorityQueue->compare = compare; // Assign the custom comparison function
  return priorityQueue;
}

/**
 * @brief  Frees the priority queue and all its nodes.
 */
void deleteCompPriorityQueue(CompPriorityQueue *priorityQueue) {
  CompPriorityNode *node = priorityQueue->head;
  while (node) {
    CompPriorityNode *prev = node;
    node = node->next;
    free(prev->data);
    free(prev);
  }
  free(priorityQueue);
}

/**
 * @brief  Inserts a new node to the priority queue depending on their priority value
 *         using the custom comparison function.
 */
void enqueueCompPQ(CompPriorityQueue *priorityQueue, void *data, int priority, bool keepHead) {
  CompPriorityNode *start = priorityQueue->head;
  CompPriorityNode *node = (CompPriorityNode *)malloc(sizeof(CompPriorityNode));
  node->data = malloc(priorityQueue->size);
  node->priority = priority;
  node->next = NULL;

  memcpy(node->data, data, priorityQueue->size);
  priorityQueue->length += 1;

  if (priorityQueue->head == NULL) {
    priorityQueue->head = node;
    return;
  }

  // Use custom comparison function
  if (priorityQueue->compare(start->data, data) > 0 && !keepHead) {
    node->next = start;
    priorityQueue->head = node;
    return;
  }

  while (start->next != NULL && priorityQueue->compare(start->next->data, data) <= 0) {
    start = start->next;
  }

  node->next = start->next;
  start->next = node;
}

/**
 * @brief  Removes the node at the head of a priority queue.
 */
bool removeCompPQ(CompPriorityQueue *priorityQueue) {
  if (priorityQueue->head == NULL) return false;

  CompPriorityNode *node = priorityQueue->head;
  priorityQueue->head = node->next;
  free(node->data);
  free(node);
  priorityQueue->length -= 1;
  return true;
}

/**
 * @brief  Removes the node at the head of a priority queue and copies the data.
 */
bool dequeueCompPQ(CompPriorityQueue *priorityQueue, void **data) {
  if (priorityQueue->head == NULL) return false;

  if (*data == NULL) *data = malloc(priorityQueue->size);

  memcpy(*data, priorityQueue->head->data, priorityQueue->size);
  return removeCompPQ(priorityQueue);
}

/**
 * @brief  Checks if the priority queue is empty.
 *
 * @param  priorityQueue Pointer to the priority queue.
 * @return true if the queue is empty, false otherwise.
 */
bool isEmptyCompPQ(CompPriorityQueue *priorityQueue) {
  return priorityQueue->head == NULL;
}

/**
 * @brief  Peeks at the node at the head of a priority queue without removing it.
 *
 * @param  priorityQueue Pointer to the priority queue.
 * @param  data Pointer to store the data of the head node.
 * @return true if a node is present, false otherwise.
 */
bool peekCompPQ(CompPriorityQueue *priorityQueue, void **data) {
  if (priorityQueue->head == NULL) return false;

  if (*data == NULL) *data = malloc(priorityQueue->size);

  memcpy(*data, priorityQueue->head->data, priorityQueue->size);
  return true;
}

#endif