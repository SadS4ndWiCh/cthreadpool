#define _GNU_SOURCE

#include <stdio.h>
#include <stdint.h>
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <pthread.h>
#include <sys/types.h>

// More than that, GET SOME HELP
#define THREADS_LIMIT 64

typedef struct {
    void (*fn)(void*);
    void *data;
} Thread_Task;

typedef struct {
    Thread_Task *items;
    size_t head;
    size_t tail;
    size_t count;
    size_t capacity;
    pthread_mutex_t mut;
} Thread_Queue;

typedef struct {
    Thread_Queue *queue;
    int *done;
    pthread_t id;
} Thread;

typedef struct {
    Thread *items;
    Thread_Queue queue;
    size_t length;
    int done;
} Thread_Pool;

int ThreadQueue_init(Thread_Queue *queue, uint32_t capacity);
void ThreadQueue_push(Thread_Queue *queue, Thread_Task task);
Thread_Task ThreadQueue_pop(Thread_Queue *queue);
void ThreadQueue_free(Thread_Queue *queue);

void *ThreadPool__handler(void *arg);
int ThreadPool_init(Thread_Pool *tp, uint8_t threads, uint32_t queueSize);
int ThreadPool_start(Thread_Pool *tp);
int ThreadPool_join(Thread_Pool tp);
void ThreadPool_done(Thread_Pool *tp);
void ThreadPool_free(Thread_Pool *tp);

int ThreadQueue_init(Thread_Queue *queue, uint32_t capacity) {
    queue->capacity = capacity;
    queue->items = malloc(sizeof(Thread_Task) * queue->capacity);
    if (queue->items == NULL) {
        fprintf(stderr, "error: failed to alloc queue\n");
        return 1;
    }

    if (pthread_mutex_init(&queue->mut, NULL) != 0) {
        fprintf(stderr, "error: failed to init queue mutex\n");
        return 1;
    }

    return 0;
}

void ThreadQueue_push(Thread_Queue *queue, Thread_Task task) {
    pthread_mutex_lock(&queue->mut);
    if (queue->count < queue->capacity) {
        queue->items[queue->tail] = task;
        queue->tail = (queue->tail + 1) % queue->capacity;
        queue->count++;
    }
    pthread_mutex_unlock(&queue->mut);
}

Thread_Task ThreadQueue_pop(Thread_Queue *queue) {
    Thread_Task task = {0};

    pthread_mutex_lock(&queue->mut);
    if (queue->count > 0) {
        task = queue->items[queue->head];
        queue->head = (queue->head + 1) % queue->capacity;
        queue->count--;
    }
    pthread_mutex_unlock(&queue->mut);

    return task;
}

void ThreadQueue_free(Thread_Queue *queue) {
    if (queue->items != NULL) {
        free(queue->items);
        queue->items = NULL;
    }
}

void *ThreadPool__handler(void *arg) {
    Thread *t = (Thread*) arg;

    while (1) {
        if (*t->done) break;

        Thread_Task task = ThreadQueue_pop(t->queue);
        if (task.data != NULL) task.fn(task.data);
        sleep(1);
    }

    return NULL;
}

int ThreadPool_init(Thread_Pool *tp, uint8_t threads, uint32_t queueSize) {
    assert(threads <= THREADS_LIMIT);

    tp->length = threads;
    tp->items = malloc(sizeof(Thread) * tp->length);
    if (tp->items == NULL) {
        fprintf(stderr, "error: failed to alloc thread pool\n");
        return 1;
    }
    memset(tp->items, 0, sizeof(Thread) * tp->length);

    if (ThreadQueue_init(&tp->queue, queueSize) != 0) {
        fprintf(stderr, "error: failed to init queue\n");
        return 1;
    }

    for (size_t i = 0; i < tp->length; ++i) {
        tp->items[i].queue = &tp->queue;
        tp->items[i].done = &tp->done;
    }

    return 0;
}

int ThreadPool_start(Thread_Pool *tp) {
    for (size_t i = 0; i < tp->length; ++i) {
        tp->items[i].queue = &tp->queue;
        tp->items[i].done = &tp->done;

        if (pthread_create(&tp->items[i].id, NULL, ThreadPool__handler, &tp->items[i]) != 0) {
            goto failed;
        }
    }

    return 0;

failed:
    for (size_t i = 0; i < tp->length; ++i) {
        pthread_cancel(tp->items[i].id);
    }
    return 1;
}

int ThreadPool_join(Thread_Pool tp) {
    for (size_t i = 0; i < tp.length; ++i) {
        if (pthread_join(tp.items[i].id, NULL) != 0) {
            goto failed;
        }

        printf("Thread Pool [%ld] finished\n", i);
    }

    return 0;

failed:
    for (size_t i = 0; i < tp.length; ++i) {
        pthread_cancel(tp.items[i].id);
    }
    
    return 1;
}

void ThreadPool_done(Thread_Pool *tp) {
    tp->done = 1;
}

void ThreadPool_free(Thread_Pool *tp) {
    if (tp->items != NULL) {
        free(tp->items);
        tp->items = NULL;
    }

    ThreadQueue_free(&tp->queue);
}

void fibonnaci(void *data) {
    int value = *(int*) data;

    uint64_t a = 0;
    uint64_t b = 1;

    for (int i = 0; i < value; ++i) {
        a = (a + b) ^ b;
        b = a ^ b;
        a = a ^ b;
    }

    printf("[FIBONNACI WORKER]: Fib(%d) = %ld\n", value, a);
    free(data);
}

int main(void) {
    Thread_Pool tp = {0};
    if (ThreadPool_init(&tp, 4, 100) != 0) {
        fprintf(stderr, "error: failed to init thread pool\n");
        return 1;
    }

    for (size_t i = 0; i < 10; ++i) {
        Thread_Task task = {0};
        task.fn = fibonnaci;
        task.data = malloc(sizeof(int));
        *((int*) task.data) = i;

        ThreadQueue_push(&tp.queue, task);
    }

    if (ThreadPool_start(&tp) != 0) {
        fprintf(stderr, "error: failed to start workers\n");
        return 1;
    }

    while (1) {
        if (tp.queue.count == 0) break;
        sleep(1);
    }

    ThreadPool_done(&tp);

    if (ThreadPool_join(tp) != 0) {
        fprintf(stderr, "error: failed to wait threads finish\n");
        return 1;
    }

    ThreadPool_free(&tp);

    return 0;
}
