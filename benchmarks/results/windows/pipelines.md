Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              126.87 |            7,881.91 |    0.9% |      6.90 | `fixed_pool_resource / 1 KB writes`
|              112.56 |            8,883.87 |    0.7% |      6.87 | `arena_pool_resource / 1 KB writes`
|               80.36 |           12,443.94 |    0.5% |      6.88 | `fixed_pool_resource / 2 KB writes`
|               90.53 |           11,046.55 |    1.2% |      6.79 | `arena_pool_resource / 2 KB writes`
|               58.74 |           17,024.54 |    2.2% |      6.83 | `fixed_pool_resource / 4 KB writes`
|               57.63 |           17,353.31 |    2.8% |      6.67 | `arena_pool_resource / 4 KB writes`
|               48.03 |           20,819.46 |    0.7% |      6.86 | `fixed_pool_resource / 8 KB writes`
|               45.97 |           21,755.22 |    0.8% |      6.85 | `arena_pool_resource / 8 KB writes`
|               44.41 |           22,518.16 |    1.0% |      6.94 | `fixed_pool_resource / 16 KB writes`
|               45.25 |           22,097.94 |    0.9% |      6.86 | `arena_pool_resource / 16 KB writes`
|               39.37 |           25,400.10 |    1.1% |      6.83 | `fixed_pool_resource / 32 KB writes`
|               39.42 |           25,366.00 |    0.9% |      6.92 | `arena_pool_resource / 32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            53.86 GB | `fixed_pool_resource / 1 KB writes`
|            60.82 GB | `arena_pool_resource / 1 KB writes`
|            85.34 GB | `fixed_pool_resource / 2 KB writes`
|            73.41 GB | `arena_pool_resource / 2 KB writes`
|           113.61 GB | `fixed_pool_resource / 4 KB writes`
|           111.41 GB | `arena_pool_resource / 4 KB writes`
|           140.05 GB | `fixed_pool_resource / 8 KB writes`
|           145.58 GB | `arena_pool_resource / 8 KB writes`
|           153.70 GB | `fixed_pool_resource / 16 KB writes`
|           149.87 GB | `arena_pool_resource / 16 KB writes`
|           172.03 GB | `fixed_pool_resource / 32 KB writes`
|           173.79 GB | `arena_pool_resource / 32 KB writes`
