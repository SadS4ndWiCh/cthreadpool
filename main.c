#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <pthread.h>
#include <sys/types.h>

typedef struct {
    void **items;
    size_t head;
    size_t tail;
    size_t count;
    size_t capacity;
    pthread_mutex_t mu;
} Thread_Queue;

typedef struct {
    void (*worker)(void*);
    Thread_Queue *queue;
    int *done;
} Thread_Arg;

typedef struct {
    pthread_t *items;
    size_t length;
    int done;
    void (*worker)(void*);
    Thread_Queue queue;
} Thread_Pool;

int ThreadQueue_init(Thread_Queue *queue) {
    queue->items = malloc(sizeof(void*) * queue->capacity);
    if (queue->items == NULL) {
        fprintf(stderr, "error: failed to alloc queue\n");
        return 1;
    }

    if (pthread_mutex_init(&queue->mu, NULL) != 0) {
        fprintf(stderr, "error: failed to init queue mutex\n");
        return 1;
    }

    return 0;
}

void ThreadQueue_push(Thread_Queue *queue, void *data) {
    pthread_mutex_lock(&queue->mu);
    if (queue->count < queue->capacity) {
        queue->items[queue->tail] = data;
        queue->tail = (queue->tail + 1) % queue->capacity;
        queue->count++;
    }
    pthread_mutex_unlock(&queue->mu);
}

void* ThreadQueue_pop(Thread_Queue *queue) {
    void *data = NULL;
    pthread_mutex_lock(&queue->mu);
    if (queue->count > 0) {
        data = queue->items[queue->head];
        queue->head = (queue->head + 1) % queue->capacity;
        queue->count--;
    }
    pthread_mutex_unlock(&queue->mu);
    return data;
}

void *ThreadPool__handler(void *arg) {
    Thread_Arg *targ = (Thread_Arg*) arg;

    while (1) {
        if (*targ->done) break;

        void *data = ThreadQueue_pop(targ->queue);
        if (data != NULL) targ->worker(data);
        sleep(1);
    }

    free(arg);
    return NULL;
}

int ThreadPool_init(Thread_Pool *tp) {
    tp->items = malloc(sizeof(pthread_t) * tp->length);
    if (tp->items == NULL) {
        fprintf(stderr, "error: failed to alloc thread pool\n");
        return 1;
    }

    for (size_t i = 0; i < tp->length; ++i) {
        Thread_Arg *arg = malloc(sizeof(*arg));
        memset(arg, 0, sizeof(*arg));
        arg->worker = tp->worker;
        arg->queue = &tp->queue;
        arg->done = &tp->done;

        if (pthread_create(&tp->items[i], NULL, ThreadPool__handler, arg) != 0) {
            goto failed;
        }
    }

    return 0;

failed:
    for (size_t i = 0; i < tp->length; ++i) {
        pthread_cancel(tp->items[i]);
    }

    return 1;
}

int ThreadPool_join(Thread_Pool tp) {
    for (size_t i = 0; i < tp.length; ++i) {
        if (pthread_join(tp.items[i], NULL) != 0) {
            goto failed;
        }

        printf("Thread Pool [%ld] finished\n", i);
    }

    return 0;

failed:
    for (size_t i = 0; i < tp.length; ++i) {
        pthread_cancel(tp.items[i]);
    }
    
    return 1;
}

void ThreadPool_done(Thread_Pool *tp) {
    tp->done = 1;
}

void worker(void *data) {
    int value = *(int*) data;

    int a = 1;
    int b = 1;

    for (int i = 0; i < value; ++i) {
        int c = a;
        a += b;
        b = c;
    }

    printf("[FIBONNACI WORKER]: Fib(%d) = %d\n", value, b);
    free(data);
}

int main(void) {
    Thread_Pool tp = {0};
    tp.worker = worker;
    tp.length = 4;
    tp.queue.capacity = 20;

    if (ThreadQueue_init(&tp.queue) != 0) {
        fprintf(stderr, "error: failed to init queue\n");
        return 1;
    }

    for (size_t i = 0; i < 20; ++i) {
        int *data = malloc(sizeof(int));
        *data = i;
        ThreadQueue_push(&tp.queue, data);
    }

    if (ThreadPool_init(&tp) != 0) {
        fprintf(stderr, "error: failed to init thread pool\n");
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

    return 0;
}
