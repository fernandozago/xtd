Machine Spec:
  CPU model: Intel(R) Core(TM) i5-1035G7 CPU @ 1.20GHz
  CPU cores (physical/logical per socket): 4 / 8
  Memory: 14.4625 GiB total

Warning, results might be unstable:
* CPU frequency scaling enabled: CPU 0 between 400.0 and 3,700.0 MHz
* Turbo is enabled, CPU frequency will fluctuate

Recommendations
* Use 'pyperf system tune' before benchmarking. See https://github.com/psf/pyperf

|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              288.19 |            3,469.91 |    1.3% |      6.88 | `fixed_pool_resource / 1 KB writes`
|              314.40 |            3,180.64 |    0.9% |      6.85 | `arena_pool_resource / 1 KB writes`
|              188.20 |            5,313.50 |    2.8% |      6.98 | `fixed_pool_resource / 2 KB writes`
|              186.14 |            5,372.26 |    1.1% |      6.92 | `arena_pool_resource / 2 KB writes`
|              124.88 |            8,007.91 |    3.4% |      6.68 | `fixed_pool_resource / 4 KB writes`
|              127.83 |            7,823.16 |    0.8% |      6.83 | `arena_pool_resource / 4 KB writes`
|               89.28 |           11,201.02 |    1.4% |      6.86 | `fixed_pool_resource / 8 KB writes`
|               91.96 |           10,873.74 |    2.4% |      7.01 | `arena_pool_resource / 8 KB writes`
|               85.54 |           11,690.33 |    1.9% |      6.90 | `fixed_pool_resource / 16 KB writes`
|               83.53 |           11,971.07 |    2.7% |      6.85 | `arena_pool_resource / 16 KB writes`
|               88.35 |           11,318.04 |    4.1% |      6.98 | `fixed_pool_resource / 32 KB writes`
|               89.68 |           11,150.28 |    1.5% |      7.03 | `arena_pool_resource / 32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            23.44 GB | `fixed_pool_resource / 1 KB writes`
|            21.33 GB | `arena_pool_resource / 1 KB writes`
|            36.42 GB | `fixed_pool_resource / 2 KB writes`
|            36.65 GB | `arena_pool_resource / 2 KB writes`
|            51.71 GB | `fixed_pool_resource / 4 KB writes`
|            52.26 GB | `arena_pool_resource / 4 KB writes`
|            75.41 GB | `fixed_pool_resource / 8 KB writes`
|            75.48 GB | `arena_pool_resource / 8 KB writes`
|            80.75 GB | `fixed_pool_resource / 16 KB writes`
|            81.78 GB | `arena_pool_resource / 16 KB writes`
|            77.96 GB | `fixed_pool_resource / 32 KB writes`
|            76.96 GB | `arena_pool_resource / 32 KB writes`
