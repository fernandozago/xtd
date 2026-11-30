Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              175.21 |            5,707.38 |    0.4% |      6.78 | `fixed_pool_resource / 1 KB writes`
|              183.65 |            5,445.27 |    0.6% |      6.77 | `arena_pool_resource / 1 KB writes`
|              100.56 |            9,944.60 |    0.7% |      6.89 | `fixed_pool_resource / 2 KB writes`
|              106.37 |            9,401.37 |    2.3% |      6.97 | `arena_pool_resource / 2 KB writes`
|               58.14 |           17,198.60 |    0.8% |      6.84 | `fixed_pool_resource / 4 KB writes`
|               55.44 |           18,036.57 |    0.7% |      6.82 | `arena_pool_resource / 4 KB writes`
|               62.88 |           15,902.19 |    0.5% |      6.88 | `fixed_pool_resource / 8 KB writes`
|               52.33 |           19,109.68 |    0.9% |      6.96 | `arena_pool_resource / 8 KB writes`
|               37.52 |           26,649.21 |    1.0% |      6.56 | `fixed_pool_resource / 16 KB writes`
|               37.25 |           26,847.99 |    0.7% |      6.89 | `arena_pool_resource / 16 KB writes`
|               35.79 |           27,943.20 |    0.7% |      6.85 | `fixed_pool_resource / 32 KB writes`
|               34.91 |           28,641.53 |    1.1% |      6.83 | `arena_pool_resource / 32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            37.77 GB | `fixed_pool_resource / 1 KB writes`
|            36.03 GB | `arena_pool_resource / 1 KB writes`
|            67.75 GB | `fixed_pool_resource / 2 KB writes`
|            63.06 GB | `arena_pool_resource / 2 KB writes`
|           114.97 GB | `fixed_pool_resource / 4 KB writes`
|           119.77 GB | `arena_pool_resource / 4 KB writes`
|           107.48 GB | `fixed_pool_resource / 8 KB writes`
|           129.88 GB | `arena_pool_resource / 8 KB writes`
|           168.52 GB | `fixed_pool_resource / 16 KB writes`
|           181.50 GB | `arena_pool_resource / 16 KB writes`
|           189.05 GB | `fixed_pool_resource / 32 KB writes`
|           193.04 GB | `arena_pool_resource / 32 KB writes`
