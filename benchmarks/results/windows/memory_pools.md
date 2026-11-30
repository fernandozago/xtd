Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|               ms/GB |                GB/s |    err% |     total | xtd custom allocator throughput
|--------------------:|--------------------:|--------:|----------:|:--------------------------------
|                1.34 |              746.49 |    0.4% |      9.95 | `fixed_pool_resource / allocate+deallocate(1)`
|                1.13 |              887.02 |    0.1% |      9.93 | `arena_pool_resource / allocate+deallocate(1)`
|                3.11 |              321.57 |    0.2% |      9.94 | `unsynchronized_pool_resource / allocate+deallocate(1)`
|                2.40 |              416.26 |    0.4% |      9.93 | `fixed_pool_resource / deque-fifo-burst(32)`
|                1.85 |              539.77 |    0.2% |      9.80 | `arena_pool_resource / deque-fifo-burst(32)`
|                3.87 |              258.15 |    0.4% |      9.93 | `unsynchronized_pool_resource / deque-fifo-burst(32)`
