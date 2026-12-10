#define THREADPOOL_IMPLEMENTATION
#include "threadpool.h"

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
