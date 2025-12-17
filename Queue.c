/*
    Blocking concurrent queue data structure.
*/

#include <stdlib.h> 
#include <stdio.h>
#include <stdbool.h>
#include "Queue.h"

#define ERROR(_s) fprintf(stderr, "%s\n", _s)
#define SUCCESS 1
#define FAILURE NULL

// Prototype Declarations
int isFull(Queue_t *this);
int isEmpty(Queue_t *this);
int lockMutex(pthread_mutex_t *mutex);
int unlockMutex(pthread_mutex_t *mutex);
int initialiseMutexLocks(Queue_t *queue);

void
destroyQueue(Queue_t *queue){
    while(queue->front != NULL){ // iterate through remaining nodes in queue and free
        ListNode_t *head = queue->front;
        queue->front = queue->front->next;
        head->destroyListNode(head);
    }
    pthread_mutex_destroy(&(queue->enqueue_lock));
	pthread_mutex_destroy(&(queue->dequeue_lock));
    free(queue);
}

int
isFull(Queue_t *this){ // check if full 
    return (this->max_size == this->current_size);
}

int
isEmpty(Queue_t *this){ // check if empty
    return (this->current_size == 0);
}

void
enqueue(Queue_t *this, void *payload){
    ListNode_t *new_list_node = createListNode(payload, NULL);
    
    lockMutex(&this->enqueue_lock); // __START OF CRITICAL SECTION__

    // Only allowing one EOS_token to be in queue
    if(payload == EOS_TOKEN){
        if(this->EOS_seen == true){
            free(new_list_node);
            unlockMutex(&this->enqueue_lock); // __END OF CRITICAL SECTION__
            return; // no point enqueuing another EOS_token
        }else{
            this->EOS_seen = true;
        }
    }
    
    while(isFull(this)){ // atomic read of current_size
    } // wait for dequeue

    // Priority queue where EOS has lowest priority, and all other elements have equal priority 
    if(this->EOS_seen && payload != EOS_TOKEN){ // move EOS to the end of queue
        new_list_node->payload = EOS_TOKEN;
        this->back->payload = payload;
    }

    this->back->next = new_list_node; // logically append to list
    this->back = this->back->next; // update tail to point at new last element

    this->current_size++;
    unlockMutex(&this->enqueue_lock); // __END OF CRITICAL SECTION__
}

void* 
dequeue(Queue_t *this){
    lockMutex(&this->dequeue_lock); // __START OF CRITICAL SECTION__
    
    while(isEmpty(this)){
    } // wait for enqueue

    void *payload = this->front->next->payload; // get value
    
    if(payload == EOS_TOKEN){
        unlockMutex(&this->dequeue_lock); // __END OF CRITICAL SECTION__
        return EOS_TOKEN;
    } // don't want to take EOS_token off queue because other threads need to read it

    ListNode_t *old_head = this->front; // keep memory reference for reclaiming
    this->front = this->front->next;    // change head
    this->current_size--;

    unlockMutex(&this->dequeue_lock); // __END OF CRITICAL SECTION__
    old_head->destroyListNode(old_head); // not needed inside critical region because no other thread can access it.
    return payload;
}

// Mutex code

int
lockMutex(pthread_mutex_t *mutex){
    int err_num;
    if((err_num = pthread_mutex_lock(mutex)) != 0){
        fprintf(stderr, "lockMutex(); failed, (err_num = %i) \n", err_num);
        return 0;
    }
    return SUCCESS;
}

int 
unlockMutex(pthread_mutex_t *mutex){
    int err_num;
    if((err_num = pthread_mutex_unlock(mutex)) != 0){
        fprintf(stderr, "unlockMutex(); failed, (err_num = %i) \n", err_num);
        return 0;
    }
    return SUCCESS;
}

int
initialiseMutexLocks(Queue_t *queue){
    int err_num;
    if((err_num = pthread_mutex_init(&queue->enqueue_lock, NULL)) != 0){
        fprintf(stderr, "initialiseMutexLocks(); failed, couldn't initialise enqueue_lock (err_num = %i) \n", err_num);
        return 0;
    }
    if((err_num = pthread_mutex_init(&queue->dequeue_lock, NULL)) != 0){
        fprintf(stderr, "initialiseMutexLocks(); failed, couldn't initialise dequeue_lock (err_num = %i) \n", err_num);
        return 0;
    }
    return SUCCESS;
}


// Create bounded queue
Queue_t*
createQueue(int max_size){
    if(max_size <= 0){ // safe programming
        fprintf(stderr, "Queue can't have a max size of %i\n", max_size);
        return NULL;
    }
    
    Queue_t *new_queue = (Queue_t *)malloc (sizeof(Queue_t));
    if(new_queue == NULL){
        fprintf(stderr, "createQueue(); malloc failed; \n");
        return FAILURE;
    }
    // local variables
    new_queue->front = createListNode(NULL, NULL); // sentinel, place holder node with a meaningless value
    new_queue->back = new_queue->front;
    new_queue->current_size = 0;
    new_queue->EOS_seen = false;
    new_queue->max_size = max_size;
    
    // Mutex variables
    if(initialiseMutexLocks(new_queue) != SUCCESS){
        fprintf(stderr, "createQueue(); failed, couldn't set up mutex locks; \n");
        return FAILURE;
    }
    
    // function pointers
    new_queue->enqueue = enqueue;
    new_queue->dequeue = dequeue;
    new_queue->destroyQueue = destroyQueue;
    return new_queue;
}

