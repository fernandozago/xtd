Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|            ns/items |             items/s |    err% |     total | xtd::concurrent_cache throughput
|--------------------:|--------------------:|--------:|----------:|:---------------------------------
|              671.25 |        1,489,753.66 |   30.3% |     11.55 | :wavy_dash: `insert_or_assign` (Unstable with ~436,969.0 iters. Increase `minEpochIterations` to e.g. 4369690)
|              823.79 |        1,213,900.36 |   28.8% |     11.07 | :wavy_dash: `get_or_create(ttl: 0ms)` (Unstable with ~385,699.3 iters. Increase `minEpochIterations` to e.g. 3856993)
|            1,102.01 |          907,429.08 |   20.8% |     11.32 | :wavy_dash: `get_or_create(ttl: 1ms)` (Unstable with ~288,402.9 iters. Increase `minEpochIterations` to e.g. 2884029)
|              717.68 |        1,393,376.44 |   29.4% |     11.93 | :wavy_dash: `get / pre-populated-cache` (Unstable with ~464,482.6 iters. Increase `minEpochIterations` to e.g. 4644826)
