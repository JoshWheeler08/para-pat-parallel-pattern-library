# Para-Pat: Parallel Pattern Library

A flexible C library that provides common parallel programming patterns (skeletons) for multi-core architectures, allowing developers to easily parallelize their code without manually implementing threading infrastructure.

## Features

- **Farm Pattern**: Parallel task distribution across multiple worker threads
- **Pipeline Pattern**: Multi-stage processing with parallel stages
- **Pattern Composition**: Support for nested patterns (Farm within Pipeline, Pipeline within Farm)
- **Flexible Queue Management**: Configurable per-worker or shared queues to optimize for different workloads
- **Generic Worker Functions**: Type-agnostic worker interface using `void*` for maximum flexibility

![Farms and Pipelines](farms-and-pipelines.png)

## Architecture

The library consists of three main components:

- **para-pat**: Core parallel pattern implementations (Farm and Pipeline)
- **Queue**: Thread-safe blocking queue with priority EOS (End-of-Stream) token handling
- **ListNode**: Supporting linked list data structure

### Key Design Features

1. **Flexible Queue Architecture**: Workers can have individual queues or share a common queue, allowing optimization based on task granularity and contention concerns.

2. **Generic Worker Interface**: All worker functions use `void*` arguments and return values, providing complete flexibility while maintaining type safety at the application level.

3. **EOS Token Management**: End-of-stream tokens coordinate worker termination and prevent race conditions in nested patterns.

4. **Recursive Pattern Nesting**: Support for unlimited nesting depth through the `Worker_details_t` structure.

## Building

From the project root directory:

```bash
make clean
make
```

This will compile the library and test suite.

## Running Tests

Execute the correctness test suite:

```bash
./tests
```

The test suite includes 14 comprehensive tests covering:

- Simple farm patterns
- Simple pipeline patterns
- Nested farm-in-pipeline configurations
- Nested pipeline-in-farm configurations
- Complex multi-level nesting scenarios

## Performance Testing

Performance test scripts are located in the `Scripts/` directory. Navigate to this directory before running:

```bash
cd Scripts
chmod +x *.sh  # Grant execution permissions if needed
```

### Available Performance Tests

1. **Complete Performance Suite**

   ```bash
   ./run_performance_tests.sh
   ```

   Runs all performance tests and outputs results to text files.

2. **Convolution Tests**

   ```bash
   ./run_convolution_on_cores.sh
   ```

   Tests the convolution workload with varying core counts (2, 4, 6 cores).

3. **Example Tests**

   ```bash
   ./run_example_on_cores.sh
   ```

   Tests the example workload with varying core counts.

4. **Chunking Analysis**

   ```bash
   ./run_convolution_chunking_tests.sh
   ```

   Investigates the effects of task chunking on performance.

5. **Memory Analysis**
   ```bash
   ./memoryAnalysisOfTests.sh
   ```
   Runs Valgrind memory leak detection on the test suite.

### Core Management Utilities

- `turnoffcores.sh`: Disable a specified number of CPU cores
- `turnonallcores.sh`: Re-enable all CPU cores

## Usage Examples

### Simple Farm Pattern

```c
Queue_t *input_queues[NUM_WORKERS];
Queue_t *output_queue = newQueue(QUEUE_SIZE);

// Initialize input queues and populate with tasks
// ...

Worker_details_t worker_details = {.type = NORMAL};
farm(NUM_WORKERS, input_queues, output_queue, worker_function, worker_details);
```

### Simple Pipeline Pattern

```c
Worker_t stages[] = {stage1_function, stage2_function, stage3_function};
Worker_details_t stage_details[] = {
    {.type = NORMAL},
    {.type = NORMAL},
    {.type = NORMAL}
};

pipeline(3, input_queue, output_queue, stages, INTERMEDIATE_QUEUE_SIZE, stage_details);
```

### Nested Patterns (Pipeline with Farm)

```c
Worker_details_t farm_details;
set_farm_arguments(&farm_details, NUM_WORKERS, worker_function, NULL);

Worker_details_t stage_details[] = {
    {.type = NORMAL},
    {.type = FARM},  // This stage is a farm
    {.type = NORMAL}
};
stage_details[1].FARM_DETAILS = farm_details.FARM_DETAILS;

pipeline(3, input_queue, output_queue, stages, QUEUE_SIZE, stage_details);
```

See `tests.c` for comprehensive usage examples.

## Performance Characteristics

### Task Granularity

The library performs best with coarse-grained tasks. For fine-grained tasks, thread creation overhead may dominate execution time.

**Recommendations:**

- **Fine-grained tasks** (< 1ms): Consider task chunking or sequential execution
- **Medium-grained tasks** (1-100ms): Farm pattern with shared queue
- **Coarse-grained tasks** (> 100ms): Farm pattern with per-worker queues or complex nested patterns

### Pattern Selection Guidelines

**Farm Pattern:**

- Best for: Independent, parallelizable tasks of similar complexity
- Time complexity: `max(T_emitter, T_collector, T_worker / N_workers)`
- Scales well with increasing task granularity

**Pipeline Pattern:**

- Best for: Sequential stages with distinct operations
- Time complexity: `T_bottleneck_stage + T_queue_overhead`
- Limited by the slowest stage (bottleneck)

**Pipeline with Farm (Recommended):**

- Best for: Multi-stage processing where one or more stages are computationally intensive
- Combines benefits of both patterns
- Time complexity: `T_slowest_farm`

### Observed Performance Results

Testing on various workloads (image convolution, recursive calculations) showed:

1. **Pipeline with Farm** consistently outperforms other configurations for complex workloads
2. **Simple Farm** performs well but includes overhead from task distribution stages
3. **Farm with Pipeline with Farm** can suffer from excessive thread creation overhead
4. Performance scales linearly with core count up to the number of stages/workers
5. Chunking provides 20-40% performance improvements for medium to coarse-grained tasks

## Memory Management

The library is designed to be memory-safe. All performance tests pass Valgrind with no memory leaks when properly used.

**Important**: Users are responsible for:

- Allocating and freeing task data passed through queues
- Properly managing worker function resources
- Destroying queues after pattern execution completes

## API Reference

### Core Functions

```c
void farm(int num_workers, Queue_t **input_queues, Queue_t *output_queue,
          Worker_t worker, Worker_details_t worker_details);

void pipeline(int num_stages, Queue_t *input_queue, Queue_t *output_queue,
              Worker_t *stages, int intermediate_queue_size,
              Worker_details_t *stage_details);

void puttask(Queue_t *queue, void *task);
void *gettask(Queue_t *queue);
```

### Helper Functions

```c
void set_farm_arguments(Worker_details_t *worker_details, int num_workers,
                        Worker_t worker_func, Worker_details_t *farm_worker_details);

void set_pipeline_arguments(Worker_details_t *worker_details, int num_stages,
                            int intermediate_queue_size, Worker_t *stages,
                            Worker_details_t *pipeline_stage_details);
```

### Queue Operations

```c
Queue_t* newQueue(int size);
void enqueue(Queue_t *queue, void *item);
void* dequeue(Queue_t *queue);
void destroyQueue(Queue_t *queue);
```

## Project Structure

```
.
├── README.md                          # This file
├── Makefile                           # Build configuration
├── para-pat.h                         # Parallel pattern library interface
├── para-pat.c                         # Parallel pattern library implementation
├── Queue.h                            # Thread-safe queue interface
├── Queue.c                            # Thread-safe queue implementation
├── ListNode.h                         # Linked list interface
├── ListNode.c                         # Linked list implementation
├── tests.c                            # Correctness test suite
├── example.c                          # Example usage and performance tests
├── convolution.c                      # Image convolution performance tests
├── myassert.h                         # Custom assertion macros
├── images/                            # Test image data
│   └── create_inputs                  # Image generation script
└── Scripts/                           # Performance testing scripts
    ├── run_performance_tests.sh
    ├── run_convolution_on_cores.sh
    ├── run_example_on_cores.sh
    ├── run_convolution_chunking_tests.sh
    ├── memoryAnalysisOfTests.sh
    ├── turnoffcores.sh
    └── turnonallcores.sh
```

## Requirements

- GCC or compatible C compiler
- POSIX threads (pthreads)
- Make
- Valgrind (optional, for memory testing)

## License

This project is provided as-is for educational and research purposes.

## Contributing

Contributions are welcome! Areas for potential improvement:

- Additional parallel patterns (e.g., map-reduce, divide-and-conquer)
- Performance optimizations for fine-grained tasks
- Work-stealing queue implementation
- Dynamic worker pool sizing
