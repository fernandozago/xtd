Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              167.36 |            5,975.30 |    0.9% |      6.74 | `arena_pool_resource / 1 KB writes`
|              104.98 |            9,525.72 |    0.4% |      6.82 | `arena_pool_resource / 2 KB writes`
|               58.95 |           16,962.52 |    0.8% |      6.81 | `arena_pool_resource / 4 KB writes`
|               49.52 |           20,194.67 |    2.2% |      6.91 | `arena_pool_resource / 8 KB writes`
|               43.40 |           23,040.67 |    0.8% |      6.89 | `arena_pool_resource / 16 KB writes`
|               40.42 |           24,741.28 |    1.2% |      6.90 | `arena_pool_resource / 32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            39.43 GB | `arena_pool_resource / 1 KB writes`
|            63.54 GB | `arena_pool_resource / 2 KB writes`
|           112.94 GB | `arena_pool_resource / 4 KB writes`
|           136.15 GB | `arena_pool_resource / 8 KB writes`
|           156.15 GB | `arena_pool_resource / 16 KB writes`
|           169.44 GB | `arena_pool_resource / 32 KB writes`
