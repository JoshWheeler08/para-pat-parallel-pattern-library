/*
*   para-pat library code.
*/

#include <stdlib.h> 
#include <stdio.h>
#include <stdbool.h>
#include <errno.h>

#include "para-pat.h"

#define SUCCESS true
#define FAILURE false

#define makeThread(name, start_function, args, error_message) do{\
		if(pthread_create(name, NULL, start_function, (void *)&args)) threadError(error_message);\
} while(0)

// Outputs error message when there is an issue with thread creation
void
threadError(char *message){
	perror(message);
	fprintf(stderr, "errno = %i\n", errno);
}
 
// Used when nesting a pipeline within a farm
void 
set_pipeline_arguments(Worker_details_t *worker_details, int num_stages, int intermediate_queue_size, Worker_t *stages, Worker_details_t *pipeline_stage_details){
    worker_details->type = PIPELINE;
    worker_details->PIPELINE_DETAILS.num_stages = num_stages;
    worker_details->PIPELINE_DETAILS.intermediate_queue_size = intermediate_queue_size;
    worker_details->PIPELINE_DETAILS.pipeline_stage_details = pipeline_stage_details;
    worker_details->PIPELINE_DETAILS.stages = stages;
}

// Used when nesting a farm within a pipeline
void 
set_farm_arguments(Worker_details_t *worker_details, int num_workers, Worker_t worker_func, Worker_details_t *farm_worker_details){
    worker_details->type = FARM;
    worker_details->FARM_DETAILS.num_workers = num_workers;
    worker_details->FARM_DETAILS.farm_worker = worker_func;
    worker_details->FARM_DETAILS.worker_details = farm_worker_details; // the farm only consists of a NORMAL worker function
}


void 
puttask(Queue_t *queue, void *argv){
    queue->enqueue(queue, argv);
}

void*
gettask(Queue_t *queue){
    return queue->dequeue(queue); // Blocking call
}


// Helper method for pipeline - used if a Stage() fails due to invalid arguments
void 
copy_tasks_between_queues(Queue_t *input_queue, Queue_t *output_queue){
    bool EOS_seen = false;
    while(!EOS_seen){
        void *task = gettask(input_queue);
        puttask(output_queue, task); // copying each task across
        if(task == EOS_TOKEN){  // finish when EOS token seen
            EOS_seen = true;
        }
    }
}


// Nesting handlers

void*
handle_nested_pipeline(Worker_wrapper_args_t *args){
    pipeline(
        args->worker_details.PIPELINE_DETAILS.num_stages,
        args->worker_details.PIPELINE_DETAILS.stages,
        args->worker_details.PIPELINE_DETAILS.pipeline_stage_details,
        args->input_queue, // using input and output queues from parent FARM
        args->output_queue, 
        DEFAULT_QUEUE_SIZE,
        true
    );
    return NULL; // have to return something
}

void*
handle_nested_farm(Worker_wrapper_args_t *args){
    // -- Set up farm arguments -- 
    int num_workers = args->worker_details.FARM_DETAILS.num_workers;

    // Set up queues
    Queue_t *input_queues[num_workers];
    Queue_t *output_queues[num_workers];
    for(int i = 0; i < num_workers; i++){ // assigning all the input/output queues to the same memory address since only one 'in' and 'out' for pipeline
        input_queues[i] = args->input_queue;
        output_queues[i] = args->output_queue;    
    }

    // Call function
    farm(num_workers, args->worker_details.FARM_DETAILS.farm_worker, *args->worker_details.FARM_DETAILS.worker_details, input_queues, output_queues);
    
    return NULL; // have to return something
}


// -- FARM CODE -- (Pattern Implementation)

void*
worker_wrapper(void *arguments){
    Worker_wrapper_args_t *args = (Worker_wrapper_args_t *)arguments;

    if(args->worker_details.type == PIPELINE){
        return handle_nested_pipeline(args);
    }else if(args->worker_details.type == FARM){
        printf("worker_wrapper() error; no support included for farm with nested farms - aborting\n");
    }else{
        // No nesting - simple worker function
        bool EOS_seen = false;
        while(!EOS_seen){
            void *task = gettask(args->input_queue); // call never blocks - will always get EOS_token if queue empty
            if(task == EOS_TOKEN){                  
                EOS_seen = true;
            }else{
                void *next_task = args->Worker(task);
                puttask(args->output_queue, next_task); // Connecting pipelines
            }
        }
    }
    return NULL; // have to return something
}

void
farm(int num_workers, Worker_t Worker, Worker_details_t worker_details, Queue_t *input_queues[], Queue_t *output_queues[]){
    pthread_t threads[num_workers];
    Worker_wrapper_args_t args[num_workers]; // for each worker thread
    char *error_message = "Failed to create thread for farm";
    
    // Spawn Workers
    for(int i = 0; i < num_workers; i++){
        args[i].input_queue = input_queues[i]; // Wrapping arguments into a single entity
        args[i].output_queue = output_queues[i];
        args[i].Worker = Worker;
        args[i].worker_details = worker_details;
        makeThread(&threads[i], worker_wrapper, args[i], error_message);
    }
    // Wait for Workers to finish
    for(int j = 0; j < num_workers; j++){
        pthread_join(threads[j], NULL);  // to stop memory leakage
    }
    // Mark end of stream in each output queue
    for(int z = 0; z < num_workers; z++){ 
        puttask(args[z].output_queue, EOS_TOKEN);
        // (if queues are shared, then only one EOS is put on the queue [Look inside Queue.c for details])
    }
}


// -- PIPELINE CODE --

void*
stage_wrapper(void *stage_arguments){
    Worker_wrapper_args_t *args = (Worker_wrapper_args_t *)stage_arguments;

    if(args->worker_details.type == FARM){
        return handle_nested_farm(args);
        
    }else if(args->worker_details.type == PIPELINE){ // safety check
        printf("stage_wrapper() error; nested pipelines are not supported, please just add as another stage in the original pipeline - skipping this stage\n");
        copy_tasks_between_queues(args->input_queue, args->output_queue);

    }else{ // Simple Worker function
        bool EOS_seen = false;
        while(!EOS_seen){
            void *task = gettask(args->input_queue);        // will get EOS if queue empty
            if(task == EOS_TOKEN){ 
                EOS_seen = true;
                if(args->add_EOS_to_output){
                    puttask(args->output_queue, EOS_TOKEN); // copying EOS_token to output queue, so that next stage knows when the stream has ended from this stage.
                                                            // We don't want this to happen when the pipeline is nested in a farm, 
                                                            // otherwise it creates a race condition (see report) 
                }
            }else{
                void *next_task = args->Worker(task); 
                puttask(args->output_queue, next_task);     // Connecting pipelines
            }
        }
    }
    return NULL; // have to return something
}

// Creates the intermediate queues used in the pipeline
bool
create_pipe_queues(Queue_t *queues[], int start, int end, int intermediate_queue_size){
    for(int i = start; i < end; i++){
        queues[i] = createQueue(intermediate_queue_size);
        if(queues[i] == NULL){
            printf("Failed to create queue for pipe (malloc issue)\n");
            return FAILURE;
        }
    }
    return SUCCESS;
}

// Frees the intermediate queues created for the pipeline
void 
clean_up_intermediate_pipe_queues(Queue_t *queues[], int num_stages){
    // skipping starting queue - user's responsibility to free
    for(int i = 1; i < num_stages; i++){ 
        queues[i]->destroyQueue(queues[i]);
    }
    // Also not freeing final queue [num_stages + 1] since this is the output queue
}

void
pipeline(int num_stages, Worker_t stages[], Worker_details_t stage_details[], Queue_t *starting_input_queue, Queue_t *output_queue, int intermediate_queue_size, bool pipeline_nested){
    if(num_stages < 1){
        printf("Number of stages needs to be greater than 0 (inputted value was %d)\n", num_stages);
        return;
    }
    
    // Setting up queues for connecting stages
    Queue_t *queues[num_stages + 1];
    queues[0] = starting_input_queue;
    queues[num_stages] = output_queue;
    
    // Creating intermediate queues
    int start = 1;
    if(create_pipe_queues(queues, start, num_stages, intermediate_queue_size) == FAILURE){  
        return;
    }

    // Thread variables
    pthread_t threads[num_stages];
    char *error_message = "Failed to create thread for pipeline";

    // Create pipeline
    Worker_wrapper_args_t stage_arguments[num_stages];
    for(int i = 0; i < num_stages; i++){
        stage_arguments[i].input_queue = queues[i];
        stage_arguments[i].output_queue = queues[i + 1]; // Connecting pipelines through shared queues.
        stage_arguments[i].Worker = *stages[i]; 
        stage_arguments[i].worker_details = stage_details[i];
        stage_arguments[i].add_EOS_to_output = !(pipeline_nested && i == num_stages-1); // Do not put the EOS_token in the final output queue if pipeline is nested
                                                                                        // mentioned in stage_wrapper
        makeThread(&threads[i], stage_wrapper, stage_arguments[i], error_message);
    }

    // Wait for stages to complete
    for(int j = 0; j < num_stages; j++){
        pthread_join(threads[j], NULL); 
    }

    // Clean up
    clean_up_intermediate_pipe_queues(queues, num_stages);
}
