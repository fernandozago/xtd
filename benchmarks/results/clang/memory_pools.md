Machine Spec:
  CPU model: Intel(R) Core(TM) i5-1035G7 CPU @ 1.20GHz
  CPU cores (physical/logical per socket): 4 / 8
  Memory: 14.4625 GiB total


|               ms/GB |                GB/s |    err% |     total | xtd custom allocator throughput
|--------------------:|--------------------:|--------:|----------:|:--------------------------------
|                0.60 |            1,666.24 |    0.4% |      9.79 | `data_segment_storage / allocate+deallocate(1)`
|                1.27 |              785.97 |    0.2% |      9.93 | `data_segment_storage / deque-fifo-burst(32)`
