Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|            ns/items |             items/s |    err% |     total | xtd::concurrent_cache throughput
|--------------------:|--------------------:|--------:|----------:|:---------------------------------
|              736.93 |        1,356,985.00 |   27.1% |     11.73 | :wavy_dash: `insert_or_assign` (Unstable with ~456,728.1 iters. Increase `minEpochIterations` to e.g. 4567281)
|              675.65 |        1,480,051.81 |   28.8% |     10.63 | :wavy_dash: `get_or_create(ttl: 0ms)` (Unstable with ~417,813.7 iters. Increase `minEpochIterations` to e.g. 4178137)
|            1,022.05 |          978,425.88 |   22.7% |     11.51 | :wavy_dash: `get_or_create(ttl: 1ms)` (Unstable with ~321,637.6 iters. Increase `minEpochIterations` to e.g. 3216376)
|              683.75 |        1,462,520.97 |   22.7% |     12.08 | :wavy_dash: `get / pre-populated-cache` (Unstable with ~492,242.3 iters. Increase `minEpochIterations` to e.g. 4922423)
