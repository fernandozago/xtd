Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|               ms/GB |                GB/s |    err% |     total | xtd custom allocator throughput
|--------------------:|--------------------:|--------:|----------:|:--------------------------------
|                1.03 |              970.13 |    0.3% |      9.90 | `data_segment_storage / allocate+deallocate(1)`
|                1.58 |              634.49 |    0.8% |      9.90 | `data_segment_storage / deque-fifo-burst(32)`
