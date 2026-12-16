Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|            ns/items |             items/s |    err% |     total | xtd::concurrent_cache throughput
|--------------------:|--------------------:|--------:|----------:|:---------------------------------
|              735.16 |        1,360,248.80 |   28.6% |     11.67 | :wavy_dash: `insert_or_assign` (Unstable with ~450,901.4 iters. Increase `minEpochIterations` to e.g. 4509014)
|              765.38 |        1,306,538.89 |   27.3% |     10.09 | :wavy_dash: `get_or_create(ttl: 0ms)` (Unstable with ~394,418.3 iters. Increase `minEpochIterations` to e.g. 3944183)
|            1,189.85 |          840,439.69 |   21.0% |     11.58 | :wavy_dash: `get_or_create(ttl: 1ms)` (Unstable with ~268,328.7 iters. Increase `minEpochIterations` to e.g. 2683287)
|              778.79 |        1,284,040.57 |   25.1% |     12.14 | :wavy_dash: `get / pre-populated-cache` (Unstable with ~472,923.2 iters. Increase `minEpochIterations` to e.g. 4729232)
