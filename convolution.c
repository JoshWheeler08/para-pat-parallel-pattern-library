#include <png.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>
#include "para-pat.h"

int dim, nr_cpu_w, nr_gpu_w;
const int mask_dim = 8;

unsigned short **images;
unsigned short **masks;
unsigned short **out_images;

unsigned int do_chunking;
int chunk_size;
int nr_images = 20;


typedef struct chunk_obj_t{ // object for grouping tasks into chunks for varying the granularity
  int num_tasks;
  int *start;
}Chunk_obj_t;

double get_current_time() {
  static int start = 0, startu = 0;
  struct timeval tval;
  double result;

  if (gettimeofday(&tval, NULL) == -1) {
    result = -1.0;
  } else if (!start) {
    start = tval.tv_sec;
    startu = tval.tv_usec;
    result = 0.0;
  } else {
    result = (double)(tval.tv_sec - start) + 1.0e-6 * (tval.tv_usec - startu);
  }
    
  return result;
}

ushort *read_image(const char *fileName, png_uint_32 height) {
  int i, header_size = 8, is_png;
  char header[20];
  FILE *fp = fopen(fileName, "rb");

  png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
  png_infop info_ptr = png_create_info_struct(png_ptr), end_info = png_create_info_struct(png_ptr);
  
  png_bytep raw_data;
  png_bytepp row_pointers;
  png_uint_32 row_bytes;

  fread(header, 1, header_size, fp);
  is_png = !png_sig_cmp((png_bytep)header, 0, header_size);
  
  if (!is_png) {
    printf("not a png\n");
    return (NULL);
  }

  png_init_io(png_ptr, fp);
  png_set_sig_bytes(png_ptr, header_size);
  png_read_info(png_ptr, info_ptr);

  row_bytes = png_get_rowbytes(png_ptr, info_ptr);
  raw_data = (png_bytep)png_malloc(png_ptr, height * row_bytes);
  row_pointers = (png_bytepp)png_malloc(png_ptr, height * sizeof(png_bytep));

  for (i = 0; i < height; i++) {
    row_pointers[i] = raw_data + i * row_bytes;
  }
  
  png_set_rows(png_ptr, info_ptr, row_pointers);
  png_read_rows(png_ptr, row_pointers, NULL, height);

  png_free(png_ptr, row_pointers);
  png_destroy_read_struct(&png_ptr, &info_ptr, &end_info);

  fclose(fp);
  return (unsigned short *)raw_data;
}

char *get_image_name(int i) {
  // 12 base text, 4 for digits, 4 for .png and 1 for null.
  char temp[12 + 4 + 4 + 1];
  sprintf(temp, "images/image%i", i);
  strcat(temp, ".png");

  // You need 1 more for the null at the end
  char *image_n = malloc(strlen(temp) * sizeof(char) + 1);

  strcpy(image_n, temp);
  return image_n;
}

typedef struct {
  unsigned short *image;
  unsigned short *mask;
} task_t;

task_t read_image_and_mask(char *image_name_p) {
  task_t task;
  task.image = read_image(image_name_p, dim);
  task.mask = malloc(sizeof(unsigned short) * (mask_dim * mask_dim));

  float val = 1.0f / (mask_dim * 2.0f - 1.0f);

  unsigned short y = mask_dim / 2;
  for (int j = 0; j < mask_dim; j++) {
    task.mask[y * mask_dim + j] = val;
  }
    
  unsigned short x = mask_dim / 2;
  for (int j = 0; j < mask_dim; j++) {
    task.mask[j * mask_dim + x] = val;
  }
    
  return task;
}

unsigned short *process_image(task_t task) {
  unsigned short *in_image = task.image;
  unsigned short *mask = task.mask;
  unsigned short *out_image = malloc(sizeof(unsigned short) * (dim * dim));
  int vstep = mask_dim / 2;
  int hstep = mask_dim / 2;
  float sumFX;
  int left, right, top, bottom, mask_index, index;
  for (int x = 0; x < dim; x++) {
    for (int y = 0; y < dim; y++) {
      left = (x < vstep) ? 0 : (x - vstep);
      right = ((x + vstep - 1) >= dim) ? dim - 1 : (x + vstep - 1);
      top = (y < hstep) ? 0 : (y - hstep);
      bottom = ((y + hstep - 1) >= dim) ? dim - 1 : (y + hstep - 1);
      sumFX = 0;

      for (int j = left; j <= right; j++) {
        for (int k = top; k <= bottom; k++) {
          mask_index = (k - (y - hstep)) * mask_dim + (j - (x - vstep));
          index = k * dim + j;
          sumFX += ((float)in_image[index] * mask[mask_index]);
        }
      }

      sumFX += 0.5f;

      out_image[y * dim + x] = (unsigned short)sumFX;
    }
  }
  return out_image;
}

// WORKER FUNCTIONS

void*
process_image_worker(void *task){
  task_t *t = (task_t *)task;
  unsigned short *p = process_image(*t);
  free(t->mask); // May want to change this when parallelising
  free(t->image);
  return (void*)p;
}

void*
read_image_and_mask_worker(void *task){
  char *image_name_p = (char*)task;
  task_t *ret_val = (task_t *)malloc(sizeof(task_t));
  *ret_val = read_image_and_mask(image_name_p);
  free(image_name_p); 
  return (void*)ret_val;
}

void*
get_image_name_worker(void *task){
  int i = (int)task;
  return (void*)get_image_name(i);
}

void*
total_worker_function(void *t){
  if(do_chunking){
    Chunk_obj_t *chunk = (Chunk_obj_t*)t;
    for(int i = 0; i < chunk->num_tasks; i++){
      char *image_name_p = get_image_name(chunk->start[i]);
      task_t task = read_image_and_mask(image_name_p);
      unsigned short *result = process_image(task);
      free(task.mask); // May want to change this when parallelising
      free(task.image);
      free(image_name_p); // May want to change this when parallelising
    }
  }else{
    int n_i = (int)t;
    char *image_name_p = get_image_name(n_i);
    task_t task = read_image_and_mask(image_name_p);
    unsigned short *result = process_image(task);
    free(task.mask); // May want to change this when parallelising
    free(task.image);
    free(image_name_p); // May want to change this when parallelising
  }
  return NULL;
}

//

int i = 0;

long stringToInt(char *str) {
  int i, len;

  long result = 0;

  len = strlen(str);

  for (i = 0; i < len; i++) {
    result = result * 10 + (str[i] - '0');
  }
  return result;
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


// Performance tests for different configurations

double
measure_sequential_time(int *N, char *image_name_p){
  double beginning = get_current_time();

  for (int i = 0; i < nr_images; i++) {
    image_name_p = get_image_name(N[i]);
    task_t task = read_image_and_mask(image_name_p);
    out_images[i] = process_image(task);
    free(task.mask); // May want to change this when parallelising
    free(task.image);
    free(image_name_p); // May want to change this when parallelising
  }

  double end = get_current_time();
  return (end - beginning);
}

double 
measure_simple_farm_time(int *N, int nworkers){
  int max_size = nr_images + 1; // +1 to include space for the EOS token

  Queue_t *input_queues[nworkers];
  Queue_t *output_queues[nworkers];

  // Single input and output queue
  Queue_t *input_queue = createQueue(max_size);
  Queue_t *output_queue = createQueue(max_size);

  // Fill input queue
  if(do_chunking){
    int total = nr_images;
    int counter = 0;
    // Performs chunking
    while(total > 0){
      Chunk_obj_t obj;
      int remaining = total - chunk_size;
      if(remaining < 0){
        obj.num_tasks = total;
      }else{
        obj.num_tasks = chunk_size;
      }
      obj.start = &N[counter];
      counter = counter + chunk_size;
      puttask(input_queue, (void*)&obj);
      total = remaining;
    }
  }else{
    for(int i = 0; i < max_size - 1; i++){
      puttask(input_queue, INT2VOIDP(N[i])); // 1 - 100
    }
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
  farm(nworkers, total_worker_function, worker_details, input_queues, output_queues);     
  
  double end = get_current_time();  // END_TIMING

  // Cleaning up
  input_queue->destroyQueue(input_queue);
  output_queue->destroyQueue(output_queue);

  return (end - beginning);
}

double
measure_simple_pipeline_time(int *N){
  int max_size = nr_images;
  Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

  // Fill input queue
  for(int i = 0; i < max_size - 1; i++){
    puttask(starting_input_queue, INT2VOIDP(N[i])); // 1 - 100
  }
  puttask(starting_input_queue, EOS_TOKEN); // very important for ensuring the program stops

  // -- Set up pipeline --
  int num_stages = 3;

  // Set up stages
  Worker_t stages[num_stages];
  stages[0] = get_image_name_worker;
  stages[1] = read_image_and_mask_worker;
  stages[2] = process_image_worker;
  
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

double
measure_pipeline_with_farms_time(int *N, int nworkers){
  int max_size = nr_images;
  Queue_t *starting_input_queue = createQueue(max_size + 1); // + 1 for EOS

  // Fill input queue 
  for(int i = 0; i < max_size - 1; i++){
    puttask(starting_input_queue, INT2VOIDP(N[i])); // 1 - 100
  }
  puttask(starting_input_queue, EOS_TOKEN); // very important for ensuring the program stops

  // -- Set up pipeline --
  int num_stages = 3;

  // Set up stages
  Worker_t stages[num_stages];
  stages[0] = NESTED_METHOD; // get_image_name_worker
  stages[1] = NESTED_METHOD; // read_image_and_mask_worker
  stages[2] = NESTED_METHOD; // process_image_worker
  
  // Set up stage arguments 
  Worker_details_t stage_details[num_stages];
  for(int i = 0; i < num_stages; i++){
      stage_details[i].type = FARM; // all initially normal
  }

  // Setting up farm arguments
  Worker_details_t farm_worker_details;
  farm_worker_details.type = NORMAL;

  // First farm
  set_farm_arguments(&stage_details[0], nworkers, get_image_name_worker, &farm_worker_details);
  
  // Second Farm
  set_farm_arguments(&stage_details[1], nworkers, read_image_and_mask_worker, &farm_worker_details);

  // Third Farm
  set_farm_arguments(&stage_details[2], nworkers, process_image_worker, &farm_worker_details);
  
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

double
measure_farm_with_pipeline_time(int *N, int nworkers){
  int max_size = nr_images + 1; // +1 to include space for the EOS token

  Queue_t *input_queues[nworkers];
  Queue_t *output_queues[nworkers];

  // Single input and output queue
  Queue_t *input_queue = createQueue(max_size);
  Queue_t *output_queue = createQueue(max_size);

  // Fill input queue
  for(int i = 0; i < max_size - 1; i++){
    puttask(input_queue, INT2VOIDP(N[i])); // 1 - 100
  }
  puttask(input_queue, EOS_TOKEN); // very important for ensuring the program stops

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
  stages[0] = get_image_name_worker;
  stages[1] = read_image_and_mask_worker;
  stages[2] = process_image_worker;
  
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
  farm(nworkers, NESTED_METHOD, worker_details, input_queues, output_queues);     
  
  double end = get_current_time();  // END_TIMING

  // Cleaning
  input_queue->destroyQueue(input_queue);
  output_queue->destroyQueue(output_queue);

  return (end - beginning);
}

double
measure_farm_with_pipeline_with_farms_time(int *N, int nworkers, int n_embedded_workers){
  // using a single queue in farm for simplicity
  int max_size = nr_images + 1; // +1 to include space for the EOS token

  Queue_t *input_queues[nworkers];
  Queue_t *output_queues[nworkers];

  // Single input and output queue
  Queue_t *input_queue = createQueue(max_size);
  Queue_t *output_queue = createQueue(max_size);

  // Fill input queue
  for(int i = 0; i < max_size - 1; i++){
    puttask(input_queue, INT2VOIDP(N[i])); // 1 - 100
  }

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
  stages[0] = NESTED_METHOD; // FARM - get_image_name_worker
  stages[1] = NESTED_METHOD; // FARM - read_image_and_mask_worker
  stages[2] = NESTED_METHOD; // FARM - process_image_worker
  
  // Set up stage arguments
  Worker_details_t pipeline_stage_details[num_stages];
  for(int i = 0; i < num_stages; i++){
      pipeline_stage_details[i].type = FARM; // setting stage arguments
  }
  
  // -- Set up nested farm arguments -- 
  int num_workers = n_embedded_workers;
  Worker_details_t farm_worker_details;
  farm_worker_details.type = NORMAL; // the farm only consists of a NORMAL worker function
  set_farm_arguments(&pipeline_stage_details[0], num_workers, get_image_name_worker, &farm_worker_details);
  set_farm_arguments(&pipeline_stage_details[1], num_workers, read_image_and_mask_worker, &farm_worker_details);
  set_farm_arguments(&pipeline_stage_details[2], num_workers, process_image_worker, &farm_worker_details);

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

int main(int argc, char **argv) {

  char *image_name_p = NULL;
  int i = 0;
  if (argc < 4) {
    printf("use: %s <nrImages><do_chunking><chunk_size>\n", argv[0]);
    return 1;
  }

  nr_images = stringToInt(argv[1]); // The number of PNG files in 'images'
  do_chunking = stringToInt(argv[2]); // 1 = true, 0 = false
  chunk_size = stringToInt(argv[3]); 

  images = malloc(sizeof(unsigned short *) * (nr_images));
  masks = malloc(sizeof(unsigned short *) * (nr_images));
  out_images = malloc(sizeof(unsigned short *) * (nr_images));
  unsigned short *mask;
  int N[nr_images];

  for (int i = 0; i < nr_images; i++) {
    N[i] = i;
    // You get the pointer from process_image, no need to allocate.
    // out_images[i] = malloc(sizeof(unsigned short) * (dim * dim));
  }

  // Run tests
  int nworkers = 10;
  int n_embedded_workers = 4;

  // Do the configuration and granularity tests
  int number_of_configurations = 6;
  int number_of_test_repetitions = 3;
  double times[number_of_configurations][number_of_test_repetitions];
  int number_of_granularities_to_try = 5;
  
  int granularities[] = {128, 256, 512, 1024, 1200}; // (image dimensions)

  for(int granularity_test = 0; granularity_test < number_of_granularities_to_try; granularity_test++){
    
    dim = granularities[granularity_test];
    
    for(int i = 0; i < number_of_test_repetitions; i++){
      // Get sequential time
      times[0][i] =  measure_sequential_time(N, image_name_p);

      // Simple Farm without chunking
      times[1][i] = measure_simple_farm_time(N, nworkers);

      // Simple Pipeline
      times[2][i] = measure_simple_pipeline_time(N);

      // Pipeline consisting of farms
      times[3][i] = measure_pipeline_with_farms_time(N, nworkers);

      // Farm with Pipeline
      times[4][i] = measure_farm_with_pipeline_time(N, nworkers);

      // Farm with Pipeline with farms
      times[5][i] = measure_farm_with_pipeline_with_farms_time(N, nworkers, n_embedded_workers);
    }

    // Output means
    printf("\n\n--- MEAN TIMES [Granularity = %d]---\n", granularities[granularity_test]);

    printf("Sequential time = %f\n", calculate_mean(number_of_test_repetitions,times[0]));

    printf("Farm time = %f\n", calculate_mean(number_of_test_repetitions,times[1]));

    printf("Pipeline time = %f\n", calculate_mean(number_of_test_repetitions,times[2]));

    printf("Pipeline with farms time = %f\n", calculate_mean(number_of_test_repetitions,times[3]));

    printf("Farm with pipeline time = %f\n", calculate_mean(number_of_test_repetitions,times[4]));

    printf("Farm with pipeline with farm time = %f\n\n", calculate_mean(number_of_test_repetitions,times[5]));
  
  }

  for (int i = 0; i < nr_images; i++) {
    free(out_images[i]);
  }

  free(images);
  free(masks);
  free(out_images);

  return 0;
}