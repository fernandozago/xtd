Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|               ms/GB |                GB/s |    err% |     total | xtd custom allocator throughput
|--------------------:|--------------------:|--------:|----------:|:--------------------------------
|                1.30 |              768.14 |    0.4% |      9.92 | `fixed_pool_resource / allocate+deallocate(1)`
|                1.10 |              906.79 |    0.7% |      9.89 | `arena_pool_resource / allocate+deallocate(1)`
|                3.26 |              306.39 |    2.5% |     10.07 | `unsynchronized_pool_resource / allocate+deallocate(1)`
|                2.33 |              429.92 |    0.7% |      9.81 | `fixed_pool_resource / deque-fifo-burst(32)`
|                1.91 |              524.26 |    1.9% |      9.85 | `arena_pool_resource / deque-fifo-burst(32)`
|                4.01 |              249.18 |    1.5% |     10.05 | `unsynchronized_pool_resource / deque-fifo-burst(32)`
