Machine Spec:
  CPU model: Intel(R) Core(TM) i5-1035G7 CPU @ 1.20GHz
  CPU cores (physical/logical per socket): 4 / 8
  Memory: 14.4625 GiB total

Warning, results might be unstable:
* CPU frequency scaling enabled: CPU 0 between 400.0 and 3,700.0 MHz
* Turbo is enabled, CPU frequency will fluctuate

Recommendations
* Use 'pyperf system tune' before benchmarking. See https://github.com/psf/pyperf

|            ns/items |             items/s |    err% |     total | xtd::concurrent_cache throughput
|--------------------:|--------------------:|--------:|----------:|:---------------------------------
|               34.35 |       29,112,754.90 |    0.2% |     11.56 | `insert_or_assign`
|               57.33 |       17,441,497.21 |    0.9% |      9.32 | `get_or_create(ttl: 0ms)`
|              505.43 |        1,978,493.81 |    0.3% |     11.50 | `get_or_create(ttl: 1ms)`
|               50.54 |       19,787,845.90 |    0.1% |     11.57 | `get / pre-populated-cache`
