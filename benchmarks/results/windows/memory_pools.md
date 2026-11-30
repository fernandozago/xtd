Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|               ms/GB |                GB/s |    err% |     total | xtd custom allocator throughput
|--------------------:|--------------------:|--------:|----------:|:--------------------------------
|                1.31 |              763.55 |    0.5% |      9.84 | `fixed_pool_resource / allocate+deallocate(1)`
|                1.07 |              931.98 |    1.0% |      9.95 | `arena_pool_resource / allocate+deallocate(1)`
|                3.14 |              318.12 |    1.3% |      9.97 | `unsynchronized_pool_resource / allocate+deallocate(1)`
|                2.30 |              435.33 |    1.0% |      9.70 | `fixed_pool_resource / deque-fifo-burst(32)`
|                1.90 |              526.57 |    0.8% |      9.90 | `arena_pool_resource / deque-fifo-burst(32)`
|                3.88 |              258.03 |    1.2% |     10.00 | `unsynchronized_pool_resource / deque-fifo-burst(32)`
