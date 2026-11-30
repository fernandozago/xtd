Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              200.20 |            4,994.92 |    0.8% |      6.79 | `fixed_pool_resource / 1 KB writes`
|              118.29 |            8,453.48 |    1.1% |      5.90 | `arena_pool_resource / 1 KB writes`
|               82.43 |           12,131.14 |    1.2% |      6.87 | `fixed_pool_resource / 2 KB writes`
|               75.44 |           13,256.03 |    2.1% |      6.95 | `arena_pool_resource / 2 KB writes`
|               58.70 |           17,035.20 |    1.3% |      6.84 | `fixed_pool_resource / 4 KB writes`
|               53.11 |           18,829.89 |    0.6% |      6.81 | `arena_pool_resource / 4 KB writes`
|               51.54 |           19,402.63 |    0.6% |      6.88 | `fixed_pool_resource / 8 KB writes`
|               47.01 |           21,271.23 |    0.5% |      6.88 | `arena_pool_resource / 8 KB writes`
|               45.69 |           21,888.24 |    1.9% |      6.90 | `fixed_pool_resource / 16 KB writes`
|               40.88 |           24,459.00 |    0.6% |      6.88 | `arena_pool_resource / 16 KB writes`
|               42.49 |           23,536.44 |    2.8% |      6.60 | `fixed_pool_resource / 32 KB writes`
|               32.97 |           30,331.29 |    3.3% |      7.11 | `arena_pool_resource / 32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            33.34 GB | `fixed_pool_resource / 1 KB writes`
|            45.35 GB | `arena_pool_resource / 1 KB writes`
|            83.64 GB | `fixed_pool_resource / 2 KB writes`
|            90.74 GB | `arena_pool_resource / 2 KB writes`
|           113.85 GB | `fixed_pool_resource / 4 KB writes`
|           124.98 GB | `arena_pool_resource / 4 KB writes`
|           131.05 GB | `fixed_pool_resource / 8 KB writes`
|           143.51 GB | `arena_pool_resource / 8 KB writes`
|           149.95 GB | `fixed_pool_resource / 16 KB writes`
|           166.00 GB | `arena_pool_resource / 16 KB writes`
|           161.89 GB | `fixed_pool_resource / 32 KB writes`
|           206.23 GB | `arena_pool_resource / 32 KB writes`
