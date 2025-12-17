/* 
    Parallel Pattern Library Interface
*/

#ifndef _PARA_PAT_H_
#define _PARA_PAT_H_

#include "Queue.h"
#include <pthread.h>

#define INT2VOIDP(i) (void*)(uintptr_t)(i)   // Used to stop warnings in output
#define NESTED_METHOD NULL                   // Makes code more readable
#define DEFAULT_QUEUE_SIZE 256

typedef void* (*Worker_t)(void *); // Used to represent a Worker function

typedef enum stage_type{
   NORMAL,
   FARM,
   PIPELINE
}Stage_Type;


// Struct to accompany Worker function describing its parameters
typedef struct worker_details_t{
   Stage_Type type;
   union{ // only use if type != NORMAL
      struct{  // only use if type=FARM
         int num_workers; 
         Worker_t farm_worker; 
         struct worker_details_t *worker_details;        // recursive definition to allow nesting
      }FARM_DETAILS;
      struct{ // only use if type=PIPELINE
         int num_stages;
         int intermediate_queue_size;
         struct worker_details_t *pipeline_stage_details; // recursive definition to allow nesting
         Worker_t *stages;
      }PIPELINE_DETAILS;
   };
}Worker_details_t;

// Struct passed to Wrapper function for executing a Worker function 
typedef struct args_for_worker_wrapper_t{
   Queue_t *input_queue;
   Queue_t *output_queue;
   Worker_t Worker;
   Worker_details_t worker_details;
   bool add_EOS_to_output; // used for nested pipelines where we don't want this to occur (avoid race conditions in the farm between the farm and remaining stages)
} Worker_wrapper_args_t;
 
void puttask(Queue_t *queue, void *argv);

void* gettask(Queue_t *queue);

void farm(int num_workers, Worker_t worker, Worker_details_t worker_details, Queue_t *input_queues[], Queue_t *output_queues[]);

void pipeline(int num_stages, Worker_t stages[], Worker_details_t stage_details[], Queue_t *starting_input_queue, Queue_t *output_queue, int intermediate_queue_size, bool pipeline_nested);

// Helper methods 

// Used when nesting a farm within a pipeline
void set_farm_arguments(Worker_details_t *worker_details, int num_workers, Worker_t worker_func, Worker_details_t *farm_worker_details);

// Used when nesting a pipeline within a farm
void set_pipeline_arguments(Worker_details_t *worker_details, int num_stages, int intermediate_queue_size, Worker_t *stages, Worker_details_t *pipeline_stage_details);


#endif /* _PARA_PAT_H_ */