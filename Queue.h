/*
 * General Queue interface
 */

 #ifndef _queue_h_ 
 #define _queue_h_

#include <stdatomic.h>
#include <pthread.h>
#include <stdbool.h>
#include "ListNode.h"

#define EOS_TOKEN NULL

typedef struct queue_t{
    // Dynamic Queue Size
    ListNode_t *front;
    ListNode_t *back;
    int max_size;
    bool EOS_seen; // only one EOS token can be enqueued 

    // Size counter
    atomic_int current_size;
    
    // Mutex Locks
    pthread_mutex_t enqueue_lock;
    pthread_mutex_t dequeue_lock;

    // Function pointers
    void (*enqueue)(struct queue_t *this, void *payload);
    void*  (*dequeue)(struct queue_t *this);
    void (*destroyQueue)(struct queue_t *this);
} Queue_t;

Queue_t* createQueue(int max_size);

#endif /* _queue_h_ */