#include <stdio.h>
#include <time.h>
#include <sys/time.h>   // for gettimeofday()
#include "para-pat.h"

int FIB_VALUE;

// Helper methods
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

int fib(int n)
{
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

// Calculates the mean
double
calculate_mean(int argc, double *argv){
  double total = 0;
  for(int i = 0; i < argc; i++){
    total += argv[i];
  }
  return (total / (double)argc);
}

int payload1(int i)
{
   return (fib(900090000)); 
}

int payload2(int j)
{
  return (fib(900090000));
}

// void* versions of payload1/2
void*
payload1_worker(void *task){
  return (fib(FIB_VALUE)); 
}

void*
payload2_worker(void *task){
  return (fib(FIB_VALUE)); 
}

// Worker function for passing to farm
void* 
worker(void *task){
  int i = (int)task;
  //printf("%d\n", i);
  int res = payload1(i);
  int res2 = payload2(res);
  return NULL;
}

// Performs the tasks sequentially
double
measure_sequential_time(int num_iterations){
  double beginning = get_current_time(); // START_TIMING

  for (int i = 1; i < num_iterations + 1; i++) { // 1 -100 
		//printf("%d\n", i);
		int res = payload1(i);
		int res2 = payload2(res);
  }

  double end = get_current_time();  // END_TIMING
  return (end - beginning);
}

// Uses a farm to perform the tasks
double 
measure_simple_farm(int num_iterations, int nworkers){
  int max_size = num_iterations + 1; // +1 to include space for the EOS token

  Queue_t *input_queues[nworkers];
  Queue_t *output_queues[nworkers];

  // Single input and output queue
  Queue_t *input_queue = createQueue(max_size);
  Queue_t *output_queue = createQueue(max_size);

  // Fill input queue
  for(int i = 0; i < max_size - 1; i++){
    puttask(input_queue, INT2VOIDP(i + 1)); // 1 - 100
  }
  puttask(input_queue, EOS_TOKEN); // very important for ensuring the program stops

  // Assign queues
  for(int i = 0; i < nworkers; i++){
      input_queues[i] = input_queue;
      output_queues[i] = output_queue;
  }


  // Simple farm arguments
  Worker_details_t worker_details;
  worker_details.type = NORMAL;

  double beginning = get_current_time(); // START_TIMING
  
  // Create farm 
  farm(nworkers, worker, worker_details, input_queues, output_queues);     
  
  double end = get_current_time();  // END_TIMING


  // Cleaning up
  input_queue->destroyQueue(input_queue);
  output_queue->destroyQueue(output_queue);

  return (end - beginning);
}

// Uses a pipeline to perform the tasks
double
measure_simple_pipeline(int num_iterations){
  int max_size = num_iterations;
  Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

  // Fill input queue
  for(int i = 0; i < max_size; i++){
      puttask(starting_input_queue, INT2VOIDP(i + 1)); // 1 - 100
  }
  puttask(starting_input_queue, EOS_TOKEN); // very important for ensuring the program stops

  // -- Set up pipeline --
  int num_stages = 2;

  // Set up stages
  Worker_t stages[num_stages];
  stages[0] = payload1_worker;
  stages[1] = payload2_worker;
  
  // Set up stage arguments - none needed in this test (no nesting)
  Worker_details_t stage_details[num_stages];
  for(int i = 0; i < num_stages; i++){
      stage_details[i].type = NORMAL; // setting stage arguments
  }

  // Set up output queue
  Queue_t *output_queue = createQueue(DEFAULT_QUEUE_SIZE);

  double beginning = get_current_time(); // START_TIMING
  
  // Run pipeline
  pipeline(num_stages, stages, stage_details, starting_input_queue, output_queue, DEFAULT_QUEUE_SIZE, false);   

  double end = get_current_time();  // END_TIMING
  
  // Cleaning
  starting_input_queue->destroyQueue(starting_input_queue);
  output_queue->destroyQueue(output_queue);

  return (end - beginning);
}

// Use a pipeline with a nested farm to perform the tasks
double 
measure_pipeline_with_farms(int num_iterations, int nworkers){
  int max_size = num_iterations;
  Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

  // Fill input queue
  for(int i = 0; i < max_size; i++){
    puttask(starting_input_queue, INT2VOIDP(i + 1)); // 1 - 100
  }
  puttask(starting_input_queue, EOS_TOKEN); // very important for ensuring the program stops

  // -- Set up pipeline --
  int num_stages = 2;

  // Set up stages
  Worker_t stages[num_stages];
  stages[0] = NESTED_METHOD; // payload1_worker
  stages[1] = NESTED_METHOD; // payload2_worker
  
  // Set up stage arguments 
  Worker_details_t stage_details[num_stages];
  for(int i = 0; i < num_stages; i++){
      stage_details[i].type = NORMAL; // all initially normal
  }

  // Setting up farm arguments
  Worker_details_t farm_worker_details;
  farm_worker_details.type = NORMAL;

  // First farm
  set_farm_arguments(&stage_details[0], nworkers, payload1_worker, &farm_worker_details);
  
  // Second Farm
  set_farm_arguments(&stage_details[1], nworkers, payload2_worker, &farm_worker_details);
  
  // Set up output queue
  Queue_t *output_queue = createQueue(DEFAULT_QUEUE_SIZE);

  double beginning = get_current_time(); // START_TIMING
  
  // Run pipeline
  pipeline(num_stages, stages, stage_details, starting_input_queue, output_queue, DEFAULT_QUEUE_SIZE, false);   

  double end = get_current_time();  // END_TIMING

  // Cleaning
  starting_input_queue->destroyQueue(starting_input_queue);
  output_queue->destroyQueue(output_queue);

  return (end - beginning);
}

// Uses a farm with a nested pipeline to perform the tasks
double
measure_farm_with_pipeline(int num_iterations, int nworkers){
  int max_size = num_iterations + 1; // +1 to include space for the EOS token

  Queue_t *input_queues[nworkers];
  Queue_t *output_queues[nworkers];

  // Single input and output queue
  Queue_t *input_queue = createQueue(max_size);
  Queue_t *output_queue = createQueue(max_size);

  // Fill input queue
  for(int i = 0; i < max_size - 1; i++){
    puttask(input_queue, INT2VOIDP(i + 1)); // 1 - 100
  }
  puttask(input_queue, EOS_TOKEN); // very important for ensuring the program stops

  // Assign queues
  for(int i = 0; i < nworkers; i++){
      input_queues[i] = input_queue;
      output_queues[i] = output_queue;
  }

  // Set up FARM worker arguments (the PIPELINE)

  // -- Set up pipeline -- START
  int num_stages = 2;

  // Set up stages
  Worker_t stages[num_stages];
  stages[0] = payload1_worker;
  stages[1] = payload2_worker;
  
  // Set up stage arguments - none needed in this test (no further nesting)
  Worker_details_t pipeline_stage_details[num_stages];
  for(int i = 0; i < num_stages; i++){
      pipeline_stage_details[i].type = NORMAL; // setting stage arguments
  }

  // -- Set up pipeline -- END

  // Assign pipeline to farm worker function
  Worker_details_t worker_details;
  set_pipeline_arguments(&worker_details, num_stages, DEFAULT_QUEUE_SIZE, &stages[0], &pipeline_stage_details[0]);

  double beginning = get_current_time(); // START_TIMING
  
  // Create farm 
  farm(nworkers, worker, worker_details, input_queues, output_queues);     
  
  double end = get_current_time();  // END_TIMING

  // Cleaning
  input_queue->destroyQueue(input_queue);
  output_queue->destroyQueue(output_queue);

  return (end - beginning);
}

// Uses a farm with a nested pipeline with nested farms (one for each stage) to perform the tasks
double
measure_farm_with_pipeline_with_farms(int num_iterations, int nworkers, int n_embedded_workers){
  // using a single queue in farm for simplicity
  int max_size = num_iterations + 1; // +1 to include space for the EOS token

  Queue_t *input_queues[nworkers];
  Queue_t *output_queues[nworkers];

  // Single input and output queue
  Queue_t *input_queue = createQueue(max_size);
  Queue_t *output_queue = createQueue(max_size);

  // Fill input queue
  for(int i = 0; i < max_size - 1; i++){
    puttask(input_queue, INT2VOIDP(i + 1)); // 1 - 100
  }
  puttask(input_queue, EOS_TOKEN); // very important for ensuring the program stops

  // Assign queues
  for(int i = 0; i < nworkers; i++){
      input_queues[i] = input_queue;
      output_queues[i] = output_queue;
  }

  // Set up FARM worker arguments (the PIPELINE)

  // -- Set up pipeline -- START
  int num_stages = 2;

  // Set up stages
  Worker_t stages[num_stages];
  stages[0] = NESTED_METHOD; // FARM - payload1_worker
  stages[1] = NESTED_METHOD; // FARM - payload2_worker
  
  // Set up stage arguments
  Worker_details_t pipeline_stage_details[num_stages];
  for(int i = 0; i < num_stages; i++){
      pipeline_stage_details[i].type = FARM; // setting stage arguments
  }
  
  // -- Set up nested farm arguments -- 
  int num_workers = n_embedded_workers;
  Worker_details_t farm_worker_details;
  farm_worker_details.type = NORMAL; // the farm only consists of a NORMAL worker function
  set_farm_arguments(&pipeline_stage_details[0], num_workers, payload1_worker, &farm_worker_details);
  set_farm_arguments(&pipeline_stage_details[1], num_workers, payload2_worker, &farm_worker_details);

  // -- Set up pipeline -- END

  // Assign pipeline to farm worker function
  Worker_details_t worker_details;
  set_pipeline_arguments(&worker_details, num_stages, DEFAULT_QUEUE_SIZE, &stages[0], &pipeline_stage_details[0]);

  double beginning = get_current_time(); // START_TIMING

  // Create farm 
  farm(nworkers, NESTED_METHOD, worker_details, input_queues, output_queues);     

  double end = get_current_time();  // END_TIMING

  // Cleaning up
  input_queue->destroyQueue(input_queue);
  output_queue->destroyQueue(output_queue);

  return (end - beginning);
}

int 
main (){
  int nworkers = 10;
  int n_embedded_workers = 4;
  int num_iterations = 100;

  // NOTE: For these tests, I am using farms with single input queues rather than multiple input queues for simplicity

  // Setting up repeat tests
  int number_of_configurations = 6;
  int number_of_test_repetitions = 3;
  double times[number_of_configurations][number_of_test_repetitions];

  // Setting up granularity tests
  int number_of_granularities_to_try = 3;
  int granularities[] = {56255625, 225022500, 900090000}; // (x4 - geometric series)

  for(int granularity_test = 0; granularity_test < number_of_granularities_to_try; granularity_test++){
    
    FIB_VALUE = granularities[granularity_test]; // changes the value calculated by the fib function
    
    // Run Tests
    for(int i = 0; i < number_of_test_repetitions; i++){
      // Get sequential time
      times[0][i] = measure_sequential_time(num_iterations);

      // Simple Farm
      times[1][i] = measure_simple_farm(num_iterations, nworkers);

      // Simple Pipeline
      times[2][i] = measure_simple_pipeline(num_iterations);

      // Pipeline consisting of farms
      times[3][i] = measure_pipeline_with_farms(num_iterations, nworkers);

      // Farm with Pipeline
      times[4][i] = measure_farm_with_pipeline(num_iterations, nworkers);

      // Farm with Pipeline with farms
      times[5][i] = measure_farm_with_pipeline_with_farms(num_iterations, nworkers, n_embedded_workers);
    }

    // Output means
    printf("\n\n--- MEAN TIMES [Granularity = %d]---\n", granularities[granularity_test]);

    // Sequential time
    printf("Sequential Time = %f\n", calculate_mean(number_of_test_repetitions,times[0]));
    // Simple Farm
    printf("Simple Farm Time = %f\n", calculate_mean(number_of_test_repetitions,times[1]));
    // Simple Pipeline
    printf("Simple pipeline Time = %f\n", calculate_mean(number_of_test_repetitions,times[2]));
    // Pipeline consisting of farms
    printf("Pipeline with farms Time = %f\n", calculate_mean(number_of_test_repetitions,times[3]));
    // Farm with Pipeline
    printf("Farm with pipeline Time = %f\n", calculate_mean(number_of_test_repetitions,times[4]));
    // Farm with Pipeline with farms
    printf("Farm with pipeline with farm Time = %f\n\n", calculate_mean(number_of_test_repetitions,times[5])); 
  }
}