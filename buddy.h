#pragma once

#include "headers.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct process {
    int id;
    int arrival;
    int running;
    int priority;
    int memsize;
    int waiting;
    int remaining;
    int state; // 0 = Ready, 1 = Running, 2 = Finished, 4 = paused
    pid_t pid; // To store the process ID after forking
    int arrivalOrder;
    int queue_level; // for MLFQ
    bool allocated;
    int finishTime;
};

typedef struct mem_block {
    int size;
    struct process *process;
    bool isFree;
    int start;
    int end;
    struct mem_block *left;
    struct mem_block *right;
} mem_block;

typedef struct buddy {
    int size;
    mem_block *root;
} buddy;

FILE *memoryFile;


int getClosestPowerOfTwo(int size);

buddy *createBuddy(int size);

bool insertBuddy(buddy *b, struct process *process, int time);
bool insertProcess(mem_block *block, struct process *process, int closest_size, int time);

bool removeProcess(buddy *b, struct process *process);
void combineMemoryBlocks(mem_block *block);

mem_block *findBlockBySize(mem_block *block, int size);
mem_block *findBlockByProcess(mem_block *block, struct process *process);

void printBuddy(mem_block *block, int depth, const char *prefix);
bool divideBlock(mem_block *block);

mem_block *createBlock(int size, int start);
void freeBuddy(buddy *b);
void freeBlock(mem_block *block);

mem_block *createBlock(int size, int start) {
    mem_block *block = (mem_block *)malloc(sizeof(mem_block));
    block->size = size;
    block->process = NULL;
    block->isFree = true;
    block->start = start;
    block->end = start + size - 1;
    block->left = NULL;
    block->right = NULL;
    return block;
}

buddy *createBuddy(int size) {
    buddy *b = (buddy *)malloc(sizeof(buddy));
    b->size = size;
    b->root = createBlock(size, 0);
    return b;
}

void printBuddy(mem_block *block, int depth, const char *prefix) {
    if (block == NULL) return;

    printf("%*s%s%d [%d][%d-%d]\n", depth * 4, "", prefix, block->size,
           block->isFree, block->start, block->end);
           fflush(stdout);

    if (block->left != NULL || block->right != NULL) {
        printBuddy(block->right, depth + 1, "└──R:");
        printBuddy(block->left, depth + 1, "└──L:");
    }
}

int getClosestPowerOfTwo(int size) { return (int)pow(2, ceil(log2(size))); }

bool divideBlock(mem_block *block) {
    if (block->size == 1 || block->left != NULL || block->right != NULL) {
        return false;
    }
    block->left = createBlock(block->size / 2, block->start);
    block->right = createBlock(block->size / 2, block->start + block->size / 2);
    return true;
}

bool insertBuddy(buddy *b, struct process *process, int time) {
    int closest_size = getClosestPowerOfTwo(process->memsize);
    mem_block *closest = findBlockBySize(b->root, closest_size);

    if (closest) {
        closest->process = process;
        closest->isFree = false;
        process->allocated = true;
        memoryFile = fopen("memory.log", "a");
        fprintf(memoryFile,
                "At time %d allocated %d bytes for process %d from %d "
                "to %d\n",
                time, process->memsize, process->id, closest->start,
                closest->end);
        fclose(memoryFile);
        return true;
    }
    return insertProcess(b->root, process, closest_size, time);
}

bool insertProcess(mem_block *block, struct process *process, int closest_size, int time) {
    // If the block is NULL, return false.
    if (!block) return false;

    // If the block size is less than the required memory size, return false.
    if (block->size < process->memsize) return false;

    // If the block is not free, return false.
    if (!block->isFree) return false;

    // If the block is a leaf node and its size matches the closest power of two:
    if (!block->left && !block->right && block->size == closest_size) {
        block->process = process;       // Assign the process to the block.
        block->isFree = false;          // Mark the block as occupied.
        process->allocated = true;      // Mark the process as allocated.

        // Log the allocation in the memory file.
        FILE *memoryFile = fopen("memory.log", "a");
        if (memoryFile) {
            fprintf(memoryFile,
                    "At time %d allocated %d bytes for process %d from %d to %d\n",
                    time, process->memsize, process->id, block->start, block->end);
            fclose(memoryFile);
        } else {
            perror("Failed to open memory log");
        }

        return true;
    }

    // If the block is a leaf node and needs to be split to fit the process:
    if (!block->left && !block->right && block->size > process->memsize) {
        if (!divideBlock(block)) return false;  // Divide the block if possible.

        // Attempt to insert into the left child first.
        if (insertProcess(block->left, process, closest_size, time)) {
            return true;
        }

        // Fallback to the right child if the left child is not valid.
        return insertProcess(block->right, process, closest_size, time);
    }

    // If the block has children, recursively check the left and right subtrees:
    // Prioritize inserting into the left subtree.
    if (insertProcess(block->left, process, closest_size, time)) {
        return true;
    }

    // Try the right subtree only if the left subtree did not succeed.
    return insertProcess(block->right, process, closest_size, time);
}

mem_block *findBlockBySize(mem_block *block, int size) {
    if (!block) return NULL;

    if (!block->left && !block->right) {
        if (block->size == size && block->isFree) {
            return block;
        }
    }

    mem_block *leftFind = findBlockBySize(block->left, size);
    if (leftFind) return leftFind;

    return findBlockBySize(block->right, size);
}

mem_block *findBlockByProcess(mem_block *block, struct process *process) {
    if (!block) return NULL;

    printf("Checking block [%d-%d] with process ID: %d (looking for process ID: %d)\n",
           block->start, block->end, block->process ? block->process->id : -1, process->id);

    // Check if the current block has the process
    if (block->process && block->process->id == process->id) {
        printf("Found block for process %d at [%d-%d]\n", process->id, block->start, block->end);
        return block; // Stop searching once the process is found
    }

    // Check the left subtree
    if (block->left) {
        mem_block *leftFind = findBlockByProcess(block->left, process);
        if (leftFind) return leftFind; // Stop searching if found in the left subtree
    }

    // Check the right subtree
    if (block->right) {
        return findBlockByProcess(block->right, process); // Stop searching if found in the right subtree
    }

    return NULL; // Return NULL if the process is not found
}



void combineMemoryBlocks(mem_block *block) {
    // Post-order traversal to ensure children are combined first
    if (!block) return;

    combineMemoryBlocks(block->left);
    combineMemoryBlocks(block->right);

    // Only combine blocks if both children exist and are free
    if (block->left && block->right &&
        block->left->isFree && block->right->isFree) {
        
        // Ensure neither child has further divisions
        if (!block->left->left && !block->left->right &&
            !block->right->left && !block->right->right) {
            
            // Mark the parent block as free
            block->isFree = true;

            // Free the child blocks and reset pointers
            free(block->left);
            free(block->right);
            block->left = NULL;
            block->right = NULL;

            printf("Combined block at [%d-%d] with size %d\n", block->start, block->end, block->size);
        }
    }
}

bool removeProcess(buddy *b, struct process *process) {
    mem_block *block = findBlockByProcess(b->root, process);
    if (!block) {
        printf("Process %d not found in memory.\n", process->id);
        return false;
    }

    // Log the deallocation before coalescing
    FILE *memoryFile = fopen("memory.log", "a");
    if (memoryFile) {
        fprintf(memoryFile,
                "At time %d freed %d bytes for process %d from %d to %d\n",
                process->finishTime, process->memsize, process->id,
                block->start, block->end);
        fclose(memoryFile);
    } else {
        perror("Failed to open memory log for deallocation");
    }

    // Mark the block as free and clear the associated process
    block->process = NULL;
    block->isFree = true;

    // Attempt to combine adjacent free blocks
    combineMemoryBlocks(b->root);

    printf("Process %d memory deallocated and coalesced if possible.\n", process->id);
    return true;
}


void freeBlock(mem_block *block) {
    if (!block) return;
    freeBlock(block->left);
    freeBlock(block->right);
    //free(block);
    block=NULL;
}

void freeBuddy(buddy *b) { freeBlock(b->root); }