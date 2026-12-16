Machine Spec:
  CPU model: Intel(R) Core(TM) i5-1035G7 CPU @ 1.20GHz
  CPU cores (physical/logical per socket): 4 / 8
  Memory: 14.4625 GiB total

Warning, results might be unstable:
* CPU frequency scaling enabled: CPU 0 between 400.0 and 3,700.0 MHz
* Turbo is enabled, CPU frequency will fluctuate

Recommendations
* Use 'pyperf system tune' before benchmarking. See https://github.com/psf/pyperf

|               ms/GB |                GB/s |    err% |     total | xtd custom allocator throughput
|--------------------:|--------------------:|--------:|----------:|:--------------------------------
|                0.98 |            1,016.60 |    0.2% |      9.94 | `fixed_pool_resource / allocate+deallocate(1)`
|                0.97 |            1,028.56 |    0.2% |      9.93 | `arena_pool_resource / allocate+deallocate(1)`
|                5.76 |              173.70 |    0.4% |      9.80 | `unsynchronized_pool_resource / allocate+deallocate(1)`
|                1.36 |              735.94 |    0.3% |      9.93 | `fixed_pool_resource / deque-fifo-burst(32)`
|                1.20 |              834.31 |    0.1% |      9.93 | `arena_pool_resource / deque-fifo-burst(32)`
|                6.67 |              149.91 |    0.1% |      9.93 | `unsynchronized_pool_resource / deque-fifo-burst(32)`
