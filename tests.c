#include "para-pat.h"
#include <stdio.h> 
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <sys/time.h>   // for gettimeofday()
#include <unistd.h>     // for sleep()
#include "myassert.h"

int success_count = 0;
int total_count = 0;

bool time_test = false; // for debugging - used in worker functions and runTests()

double 
get_current_time(){
  static int start = 0, startu = 0;
  struct timeval tval;
  double result;
  
  if (gettimeofday(&tval, NULL) == -1)
    result = -1.0;
  else if(!start) {
    start = tval.tv_sec;
    startu = tval.tv_usec;
    result = 0.0;
  }
  else
    result = (double) (tval.tv_sec - start) + 1.0e-6*(tval.tv_usec - startu);
  
  return result;
}

void
teardown(){
}

void 
setup(){
    total_count++; // counts the number of tests run
}


// Test Worker functions
int 
fib(int n){
  int  i, Fnew, Fold, temp,ans;

    Fnew = 1;  Fold = 0;
    for ( i = 2;
	  i <= n;          /* apsim_loop 1 0 */
	  i++ )
    {
      temp = Fnew;
      Fnew = Fnew + Fold;
      Fold = temp;
    }
    ans = Fnew;
  return ans;
}

void*
worker_add_one(void *task){
    int value = (int)task;
    int return_value = value + 1;
    if(time_test){// for debugging
        //sleep(5);
        printf("ADD 1 started [%d]\n", return_value);
        //int f = fib(900090000); //- checking farm speed up
    }
    return INT2VOIDP(return_value);
}

void*
worker_subtract_one(void *task){
    int value = (int)task;
    int return_value = value - 1;
    if(time_test){ // for debugging
        //sleep(5);
        printf("SUB 2 started [%d]\n", return_value);
        // int f = fib(900090000) + fib(900090000); //- checking farm speed up
    }
    return INT2VOIDP(return_value);
}

void*
worker_multiply_two(void *task){
    int value = (int)task;
    int return_value = value * 2;
    if(time_test){ // for debugging
        //sleep(5);
        printf("MULT 3 started [%d]\n", return_value);
        //int f = fib(900090000); //- checking speed up
    }
    return INT2VOIDP(return_value);
}

void*
worker_divide_two(void *task){
    int value = (int)task;
    int return_value = value / 2;
    if(time_test){ // for debugging
        // sleep(5);
        printf("DIVIDE 4 started [%d]\n", return_value);
        //int f = fib(900090000); //- checking farm speed up
    }
    return INT2VOIDP(return_value);
}



// _HELPER_METHODS_START

void 
fill_input_queue(Queue_t *starting_input_queue, int max_size){
    // Fill input queue with values from 1 to max_size
    for(int i = 0; i < max_size; i++){
        puttask(starting_input_queue, INT2VOIDP(i + 1));
    }
    puttask(starting_input_queue, EOS_TOKEN); // very important for ensuring the program stops
}

int
calculate_total_from_output_queue(Queue_t *output_queue){
    if(output_queue == NULL){ // null safety check
        printf("Output queue for calculate_total_from_output_queue() is NULL, aborting test\n");
        return ASSERTION_FAILURE;
    }
    
    int total = 0;
    bool EOS_seen = false; // final item in output queue will be EOS
    while(!EOS_seen){
        void *result = (void *)gettask(output_queue);
        //printf("Value = %d\n", (int)result); // - for debugging
        if(result == EOS_TOKEN){
            EOS_seen = true;
        }else{
            total += (int)result;
        }
    }
    return total;
}

int 
run_pipeline_and_test_result(int num_stages, Worker_t stages[], Worker_details_t stage_details[], Queue_t *starting_input_queue, int max_size, bool pipeline_nested){
    // Run pipeline
    Queue_t *output_queue = createQueue(DEFAULT_QUEUE_SIZE);
    pipeline(num_stages, stages, stage_details, starting_input_queue, output_queue, DEFAULT_QUEUE_SIZE, pipeline_nested);

    // Get results
    int total = calculate_total_from_output_queue(output_queue);
    
    // Assertion check for correctness
    int expected_total = (max_size * (max_size + 1)) / 2; // arithmetic progression
    
    //if(expected_total != total){ - for debugging
        // printf("TEST = %d %d\n", expected_total, total);
    //    exit(1);
    //}

    assert(total == expected_total);

    // Clean up
    starting_input_queue->destroyQueue(starting_input_queue);
    output_queue->destroyQueue(output_queue);

    return TEST_SUCCESS;
}

// _HELPER_METHODS_END



// Farm correctness tests

// Test a simple farm with unique input and output queue for each worker thread
int
testFarmSkeleton(){
    int nworkers = 4;
    int max_size = 6;

    Queue_t *input_queues[nworkers];
    Queue_t *output_queues[nworkers];

    // Fill Input queues
    for(int i = 0; i < nworkers; i++){
        input_queues[i] = createQueue(max_size);
        output_queues[i] = createQueue(max_size);
        fill_input_queue(input_queues[i], 3); // 1, 2, 3
    }

    // Set up FARM worker arguments
    Worker_details_t worker_details;
    worker_details.type = NORMAL;

    // Create farm - need to profile this with default method
    farm(nworkers, worker_add_one, worker_details, input_queues, output_queues);     

    // Get results from output queues
    int total = 0;
    for(int j = 0; j < nworkers; j++){
        total += calculate_total_from_output_queue(output_queues[j]);

        // Cleaning up
        input_queues[j]->destroyQueue(input_queues[j]);
        output_queues[j]->destroyQueue(output_queues[j]);
    }
    
    // Assertion test
    int expected_total_per_queue = 9;
    int expected_total = expected_total_per_queue * nworkers;
    assert(total == expected_total);

    return TEST_SUCCESS;
}

// Test a simple farm with single input and output queue
int
testFarmSkeletonSingleQueue(){
    int nworkers = 4;
    int max_size = 12;

    Queue_t *input_queues[nworkers];
    Queue_t *output_queues[nworkers];

    // Fill Input queue
    Queue_t *input_queue = createQueue(max_size + 1); // + 1 for EOS token
    Queue_t *output_queue = createQueue(max_size + 1); // + 1 for EOS token
    
    for(int j = 0; j < nworkers; j++){
        // Putting 1,2,3 onto the queue 'n_worker' times
        puttask(input_queue, INT2VOIDP(1));
        puttask(input_queue, INT2VOIDP(2));
        puttask(input_queue, INT2VOIDP(3));
        // Assigning each worker to the same input and output queue 
        input_queues[j] = input_queue;
        output_queues[j] = output_queue;
    }
    puttask(input_queue, EOS_TOKEN); // very important for ensuring the program stops

    // Set up FARM worker arguments
    Worker_details_t worker_details;
    worker_details.type = NORMAL;

    // Create farm
    farm(nworkers, worker_add_one, worker_details, input_queues, output_queues);     

    // Get results from output queue
    int total = calculate_total_from_output_queue(output_queue);

    // Assertion test
    int expected_total_per_queue = 9;
    int expected_total = expected_total_per_queue * nworkers;
    assert(total == expected_total);

    // Cleaning up
    input_queue->destroyQueue(input_queue);
    output_queue->destroyQueue(output_queue);

    return TEST_SUCCESS;
}


// Test the sequential alternative to a farm (used for comparing speedups during debugging)
int
testFarmSkeletonSequentialAlternative(){
    int nworkers = 4;
    int max_size = 13;
    Queue_t *input_queue = createQueue(max_size);
    Queue_t *output_queue = createQueue(max_size);

    // Fill Input queue
    for(int i = 0; i < nworkers; i++){
        // Putting 1,2,3 onto the queue 'n_worker' times
        puttask(input_queue, INT2VOIDP(1));
        puttask(input_queue, INT2VOIDP(2));
        puttask(input_queue, INT2VOIDP(3));
    }
    puttask(input_queue, EOS_TOKEN);

    // Sequential alternative to farm
    for(int z = 0; z < max_size - 1; z++){
        void *task = gettask(input_queue);
        puttask(output_queue, worker_add_one(task));
    }
    puttask(output_queue, EOS_TOKEN);

    // Get result from output queue
    int total = calculate_total_from_output_queue(output_queue);

    int total_per_worker = 9; // (2 + 3 + 4)
    int expected_total = total_per_worker * nworkers;
    assert(total == expected_total);

    // Cleaning up
    input_queue->destroyQueue(input_queue);
    output_queue->destroyQueue(output_queue);

    return TEST_SUCCESS;
}



// Pipeline correctness tests

// Tests a simple pipeline
int 
testPipelineSkeleton(){
    int max_size = 10;
    Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

    fill_input_queue(starting_input_queue, max_size);

    // -- Set up pipeline --
    int num_stages = 4;

    // Set up stages
    Worker_t stages[num_stages];
    stages[0] = worker_add_one;
    stages[1] = worker_subtract_one;
    stages[2] = worker_multiply_two;
    stages[3] = worker_divide_two;
    
    // Set up stage arguments - non needed in this test (no nesting)
    Worker_details_t stage_details[num_stages];
    for(int i = 0; i < num_stages; i++){
        stage_details[i].type = NORMAL; // setting stage arguments
    }

    return run_pipeline_and_test_result(num_stages, stages, stage_details, starting_input_queue, max_size, false);
}

// Tests a pipeline with a nested farm 
int 
testPipelineSkeletonWithFarm(){    
    int max_size = 20;
    Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

    fill_input_queue(starting_input_queue, max_size);

    // -- Set up pipeline --
    int num_stages = 4;

    // Set up stages
    Worker_t stages[num_stages];
    stages[0] = worker_add_one;
    stages[1] = NESTED_METHOD; // farm worker_subtract_one
    stages[2] = worker_multiply_two;
    stages[3] = worker_divide_two;
    
    // Set up stage arguments - non needed in this test (no nesting)
    Worker_details_t stage_details[num_stages];
    for(int i = 0; i < num_stages; i++){
        stage_details[i].type = NORMAL; // setting stage arguments
    }

    // Setting up farm arguments
    int num_workers = 4;
    Worker_details_t farm_worker_details;
    farm_worker_details.type = NORMAL; // the farm only consists of a NORMAL worker function
    set_farm_arguments(&stage_details[1], num_workers, worker_subtract_one, &farm_worker_details);
    
    // Run pipeline
    return run_pipeline_and_test_result(num_stages, stages, stage_details, starting_input_queue, max_size, false);
}

// Tests the sequential alternative to a pipeline (used for comparing speedups during debugging)
int 
testPipelineSkeletonSequentialAlternative(){
    int max_size = 20;
    Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

    fill_input_queue(starting_input_queue, max_size);

    int total = 0;
    for(int j = 0; j < max_size; j++){
        void *task = gettask(starting_input_queue);
        int result = (int)worker_add_one(task);                 // Stage 1
        result = (int)worker_subtract_one(INT2VOIDP(result));   // Stage 2
        result = (int)worker_multiply_two(INT2VOIDP(result));   // Stage 3
        result = (int)worker_divide_two(INT2VOIDP(result));     // Stage 4
        total += result;
    }
    
    // Assertion check for correctness
    int expected_total = (max_size * (max_size + 1)) / 2; // arithmetic progression
    assert(total == expected_total);

    // Clean up
    starting_input_queue->destroyQueue(starting_input_queue);

    return TEST_SUCCESS;
}



// Pipeline + Farm Edge case tests

// Pipeline with a farm nested in the first stage
int 
testPipelineSkeletonWithFarmBeginning(){    
    int max_size = 10;
    Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

    // Fill input queue
    fill_input_queue(starting_input_queue, max_size);

    // -- Set up pipeline --
    int num_stages = 4;

    // Set up stages
    Worker_t stages[num_stages];
    stages[0] = NESTED_METHOD; // worker_add_one
    stages[1] = worker_subtract_one;
    stages[2] = worker_multiply_two;
    stages[3] = worker_divide_two;
    
    // Set up stage arguments - non needed in this test (no nesting)
    Worker_details_t stage_details[num_stages];
    for(int i = 0; i < num_stages; i++){
        stage_details[i].type = NORMAL; // setting stage arguments
    }

    // Setting up farm arguments
    int num_workers = 4;
    Worker_details_t farm_worker_details;
    farm_worker_details.type = NORMAL;
    set_farm_arguments(&stage_details[0], num_workers, worker_add_one, &farm_worker_details);

    // Run pipeline
    return run_pipeline_and_test_result(num_stages, stages, stage_details, starting_input_queue, max_size, false);
}

// Pipeline with a farm nested in the last stage
int 
testPipelineSkeletonWithFarmEnd(){    
    int max_size = 10;
    Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

    fill_input_queue(starting_input_queue, max_size);

    // -- Set up pipeline --
    int num_stages = 4;

    // Set up stages
    Worker_t stages[num_stages];
    stages[0] = worker_add_one;
    stages[1] = worker_subtract_one;
    stages[2] = worker_multiply_two;
    stages[3] = NESTED_METHOD; // worker_divide_two
    
    // Set up stage arguments 
    Worker_details_t stage_details[num_stages];
    for(int i = 0; i < num_stages; i++){
        stage_details[i].type = NORMAL; // setting stage arguments
    }

    // Setting up farm arguments
    int num_workers = 4;
    Worker_details_t farm_worker_details;
    farm_worker_details.type = NORMAL;
    set_farm_arguments(&stage_details[num_stages - 1], num_workers, worker_divide_two, &farm_worker_details); // the farm only consists of a NORMAL worker function

    // Run pipeline
    return run_pipeline_and_test_result(num_stages, stages, stage_details, starting_input_queue, max_size, false);
}

// Pipeline with two farms nested in the pipeline
int 
testPipelineSkeletonWithTwoFarms(){    
    int max_size = 3;
    Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

    // Fill input queue
    fill_input_queue(starting_input_queue, max_size);

    // -- Set up pipeline --
    int num_stages = 4;

    // Set up stages
    Worker_t stages[num_stages];
    stages[0] = worker_add_one;
    stages[1] = NESTED_METHOD; // worker_subtract_one
    stages[2] = worker_multiply_two;
    stages[3] = NESTED_METHOD; // worker_divide_two
    
    // Set up stage arguments
    Worker_details_t stage_details[num_stages];
    for(int i = 0; i < num_stages; i++){
        stage_details[i].type = NORMAL; // setting stage arguments
    }

    // Setting up farm arguments
    int num_workers = 4;
    Worker_details_t farm_worker_details;
    farm_worker_details.type = NORMAL;

    // First farm
    set_farm_arguments(&stage_details[1], num_workers, worker_subtract_one, &farm_worker_details);
    
    // Second Farm
    set_farm_arguments(&stage_details[3], num_workers, worker_divide_two, &farm_worker_details);
    
    // Run pipeline
    return run_pipeline_and_test_result(num_stages, stages, stage_details, starting_input_queue, max_size, false);
}

// Pipeline where all stages are farms
int 
testPipelineSkeletonAllFarms(){    
    int max_size = 10;
    Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

    // Fill input queue
    fill_input_queue(starting_input_queue, max_size);

    // -- Set up pipeline --
    int num_stages = 4;

    // Set up stages
    Worker_t stages[num_stages];
    stages[0] = NESTED_METHOD; // worker_add_one
    stages[1] = NESTED_METHOD; // worker_subtract_one
    stages[2] = NESTED_METHOD; // worker_multiply_two
    stages[3] = NESTED_METHOD; // worker_divide_two
    
    // Set up stage arguments 
    Worker_details_t stage_details[num_stages];
    Worker_details_t farm_worker_details[num_stages];
    int num_workers = 4;
    for(int i = 0; i < num_stages; i++){
        stage_details[i].type = FARM; // setting stage arguments
        stage_details[i].FARM_DETAILS.num_workers = num_workers;
        farm_worker_details[i].type = NORMAL;
        stage_details[i].FARM_DETAILS.worker_details = &farm_worker_details[i];
    }
    
    // First farm
    stage_details[0].FARM_DETAILS.farm_worker = worker_add_one;
    // Second farm
    stage_details[1].FARM_DETAILS.farm_worker = worker_subtract_one;
    // Third Farm
    stage_details[2].FARM_DETAILS.farm_worker = worker_multiply_two;
    // Fourth Farm
    stage_details[3].FARM_DETAILS.farm_worker = worker_divide_two;

    // Run pipeline
    return run_pipeline_and_test_result(num_stages, stages, stage_details, starting_input_queue, max_size, false);
}



// More Farm + Pipeline tests

// Farm with nested pipeline when using multiple input and output queues
int 
testFarmWithPipeline(){   
    int nworkers = 4;
    int max_size = 6;

    Queue_t *input_queues[nworkers];
    Queue_t *output_queues[nworkers];

    // Fill Input queues
    for(int i = 0; i < nworkers; i++){
        input_queues[i] = createQueue(max_size);
        output_queues[i] = createQueue(max_size);
        fill_input_queue(input_queues[i], 3); // 1, 2, 3
    }

    // Set up FARM worker arguments (the PIPELINE)

    // -- Set up pipeline -- START
    int num_stages = 5;

    // Set up stages
    Worker_t stages[num_stages];
    stages[0] = worker_add_one;
    stages[1] = worker_add_one; // two worker add ones!
    stages[2] = worker_subtract_one;
    stages[3] = worker_multiply_two;
    stages[4] = worker_divide_two;
    
    // Set up stage arguments - non needed in this test (no further nesting)
    Worker_details_t pipeline_stage_details[num_stages];
    for(int i = 0; i < num_stages; i++){
        pipeline_stage_details[i].type = NORMAL; // setting stage arguments
    }

    // -- Set up pipeline -- END

    // Assign pipeline to farm worker function
    Worker_details_t worker_details;
    set_pipeline_arguments(&worker_details, num_stages, DEFAULT_QUEUE_SIZE, &stages[0], &pipeline_stage_details[0]);

    // Create farm 
    farm(nworkers, NESTED_METHOD, worker_details, input_queues, output_queues);     

    // Get results from output queues
    int total = 0;
    for(int j = 0; j < nworkers; j++){
        // Sum up values in each output queue
        total += calculate_total_from_output_queue(output_queues[j]);

        // Cleaning up
        input_queues[j]->destroyQueue(input_queues[j]);
        output_queues[j]->destroyQueue(output_queues[j]);
    }

    // Assertion test
    int expected_value_per_queue = 9;
    int expected_total = expected_value_per_queue * nworkers;
    assert(total == expected_total);

    return TEST_SUCCESS;
}


// Farm with nested pipeline single input and output queue (higher contention) - helped resolve issues involving multiple EOSs being enqueued
int
testFarmWithPipelineSingleQueue(){
    // Clone of testFarmSkeleton, but replacing worker with a pipeline 
    int nworkers = 3;
    int max_size = 25;

    Queue_t *input_queues[nworkers];
    Queue_t *output_queues[nworkers];

    // Single input and output queue
    Queue_t *input_queue = createQueue(max_size);
    Queue_t *output_queue = createQueue(max_size);
    fill_input_queue(input_queue, max_size - 1); // 1 - 24 + EOS

    // Assign queues
    for(int i = 0; i < nworkers; i++){
        input_queues[i] = input_queue;
        output_queues[i] = output_queue;
    }

    // Set up FARM worker arguments (the PIPELINE)

    // -- Set up pipeline -- START
    int num_stages = 4;

    // Set up stages
    Worker_t stages[num_stages];
    stages[0] = worker_add_one;
    stages[1] = worker_subtract_one;
    stages[2] = worker_multiply_two;
    stages[3] = worker_divide_two;
    
    // Set up stage arguments - non needed in this test (no further nesting)
    Worker_details_t pipeline_stage_details[num_stages];
    for(int i = 0; i < num_stages; i++){
        pipeline_stage_details[i].type = NORMAL; // setting stage arguments
    }

    // -- Set up pipeline -- END

    // Assign pipeline to farm worker function
    Worker_details_t worker_details;
    set_pipeline_arguments(&worker_details, num_stages, DEFAULT_QUEUE_SIZE, &stages[0], &pipeline_stage_details[0]);

    // Create farm 
    farm(nworkers, NESTED_METHOD, worker_details, input_queues, output_queues);     

    // Get results from output queue
    int total = calculate_total_from_output_queue(output_queue);
    
    // Cleaning up
    input_queue->destroyQueue(input_queue);
    output_queue->destroyQueue(output_queue);

    // Assertion test
    int expected_total = ((max_size - 1) * (max_size)) / 2;; // arithmetic progression, max_size-1 because 25th element is EOS 
    assert(total == expected_total);

    return TEST_SUCCESS;
}


// Examples of embedding farms and pipelines

// Farm with (nested pipeline with nested farm) 
int
testFarmWithPipelineWithFarm(){
    // using a single queue in farm for simplicity
    int nworkers = 10;
    int max_size = 25;

    Queue_t *input_queues[nworkers];
    Queue_t *output_queues[nworkers];

    // Single input and output queue
    Queue_t *input_queue = createQueue(max_size);
    Queue_t *output_queue = createQueue(max_size);
    fill_input_queue(input_queue, max_size - 1); // 1 - 5 + EOS

    // Assign queues
    for(int i = 0; i < nworkers; i++){
        input_queues[i] = input_queue;
        output_queues[i] = output_queue;
    }

    // Set up FARM worker arguments (the PIPELINE)

    // -- Set up pipeline -- START
    int num_stages = 3;

    // Set up stages
    Worker_t stages[num_stages];
    stages[0] = worker_add_one;
    stages[1] = NESTED_METHOD; // FARM - worker_subtract_one
    stages[2] = worker_multiply_two;
    
    // Set up stage arguments
    Worker_details_t pipeline_stage_details[num_stages];
    for(int i = 0; i < num_stages; i++){
        pipeline_stage_details[i].type = NORMAL; // setting stage arguments
    }
    
    // -- Set up nested farm arguments -- 
    int num_workers = 4;
    Worker_details_t farm_worker_details;
    farm_worker_details.type = NORMAL; // the farm only consists of a NORMAL worker function
    set_farm_arguments(&pipeline_stage_details[1], num_workers, worker_subtract_one, &farm_worker_details);

    // -- Set up pipeline -- END

    // Assign pipeline to farm worker function
    Worker_details_t worker_details;
    set_pipeline_arguments(&worker_details, num_stages, DEFAULT_QUEUE_SIZE, &stages[0], &pipeline_stage_details[0]);

    // Create farm 
    farm(nworkers, worker_add_one, worker_details, input_queues, output_queues);     

    // Get results from output queue
    int total = calculate_total_from_output_queue(output_queue);
    
    // Cleaning up
    input_queue->destroyQueue(input_queue);
    output_queue->destroyQueue(output_queue);

    // Assertion test
    int expected_total = 600;
    assert(total == expected_total);

    return TEST_SUCCESS;
}

// Pipeline with (nested farm with nested pipeline)
int
testPipelineFarmPipeline(){
    int max_size = 150;
    Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

    fill_input_queue(starting_input_queue, max_size);

    // -- Set up pipeline --
    int num_stages = 4;

    // Set up stages
    Worker_t stages[num_stages];
    stages[0] = worker_add_one;
    stages[1] = NESTED_METHOD; // farm worker_subtract_one
    stages[2] = worker_multiply_two;
    stages[3] = worker_divide_two;
    
    // Set up stage arguments
    Worker_details_t stage_details[num_stages];
    for(int i = 0; i < num_stages; i++){
        stage_details[i].type = NORMAL; // setting stage arguments
    }

    // Setting up farm arguments

    int num_workers = 8;

    // Set up inner pipeline 
    int inner_num_stages = 5;
    Worker_t stages_inner[inner_num_stages];
    stages_inner[0] = worker_subtract_one;
    stages_inner[1] = worker_multiply_two;
    stages_inner[2] = worker_divide_two;
    stages_inner[3] = worker_multiply_two;
    stages_inner[4] = worker_divide_two;
    
    Worker_details_t stage_details_inner[inner_num_stages];
    for(int i = 0; i < inner_num_stages; i++){
        stage_details_inner[i].type = NORMAL; // setting stage arguments
    }

    Worker_details_t farm_worker_details;
    set_pipeline_arguments(&farm_worker_details, inner_num_stages, DEFAULT_QUEUE_SIZE, &stages_inner[0], &stage_details_inner[0]);

    // Connect inner pipeline to farm 
    
    set_farm_arguments(&stage_details[1], num_workers, NESTED_METHOD, &farm_worker_details);
    
    // Run pipeline
    return run_pipeline_and_test_result(num_stages, stages, stage_details, starting_input_queue, max_size, false);
}


// Runs each unit test
void 
runTest(int (*testFunction)(),  char *test_name) {
	setup();

    double start = get_current_time();
	if (testFunction()){
        double end = get_current_time();
        double time_elapsed = end - start;
        printf("The elapsed time for [%s] is %f seconds\n", test_name, time_elapsed);
        success_count++; // counting the number of successful tests
    }
	teardown();
}


// Executes the correctness and performance tests
int 
runTests(){
    char *name;
    
    // -- FARM TESTS
    name = "testFarmSkeleton";
    runTest(testFarmSkeleton, name);
    name = "testFarmSkeletonSingleQueue";
    runTest(testFarmSkeletonSingleQueue, name);
    name = "testFarmSkeletonSequentialAlternative";
    runTest(testFarmSkeletonSequentialAlternative, name);
    
    // -- PIPELINE TESTS
    
    name = "testPipelineSkeleton";
    runTest(testPipelineSkeleton, name);
    name = "testPipelineSkeletonWithFarm";
    runTest(testPipelineSkeletonWithFarm, name);
    name = "testPipelineSkeletonSequentialAlternative";
    runTest(testPipelineSkeletonSequentialAlternative, name);

    // PIPELINE WITH FARM edge cases
    name = "testPipelineSkeletonWithFarmBeginning";
    runTest(testPipelineSkeletonWithFarmBeginning, name);
    name = "testPipelineSkeletonWithFarmEnd";
    runTest(testPipelineSkeletonWithFarmEnd, name);
    name = "testPipelineSkeletonWithTwoFarms";
    runTest(testPipelineSkeletonWithTwoFarms, name);
    name = "testPipelineSkeletonAllFarms";
    runTest(testPipelineSkeletonAllFarms, name);

    // FARM and PIPELINE NESTINGS
    name = "testFarmWithPipeline";
    runTest(testFarmWithPipeline, name);

    name = "testFarmWithPipelineSingleQueue";
    runTest(testFarmWithPipelineSingleQueue, name);

    name = "testFarmWithPipelineWithFarm"; 
    runTest(testFarmWithPipelineWithFarm, name);

    name = "testPipelineFarmPipeline";
    runTest(testPipelineFarmPipeline, name);

	printf("\nTests complete: %d / %d tests successful.\n----------------\n", success_count, total_count);
	return success_count;
}


int 
main() {
    int number_of_repeat_tests = 100; // repeat tests multiple times (more likely to catch race conditions)
    
    for(int i = 0; i < number_of_repeat_tests; i++){
        runTests();
    }

    // Outputting results
    printf("\nEND OF TESTING\n");
    printf("Tests complete: %d / %d tests successful.\n----------------\n", success_count, total_count);
}