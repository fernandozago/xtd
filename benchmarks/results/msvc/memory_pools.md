Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|               ms/GB |                GB/s |    err% |     total | xtd custom allocator throughput
|--------------------:|--------------------:|--------:|----------:|:--------------------------------
|                1.04 |              964.80 |    1.2% |      9.83 | `data_segment_storage / allocate+deallocate(1)`
|                1.52 |              656.68 |    0.2% |      9.94 | `data_segment_storage / deque-fifo-burst(32)`
