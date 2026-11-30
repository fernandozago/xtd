Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|            ns/items |             items/s |    err% |     total | xtd::concurrent_cache throughput
|--------------------:|--------------------:|--------:|----------:|:---------------------------------
|              753.20 |        1,327,669.81 |   29.6% |     11.42 | :wavy_dash: `insert_or_assign` (Unstable with ~417,516.1 iters. Increase `minEpochIterations` to e.g. 4175161)
|              761.06 |        1,313,960.87 |   26.3% |     10.66 | :wavy_dash: `get_or_create(ttl: 0ms)` (Unstable with ~405,132.0 iters. Increase `minEpochIterations` to e.g. 4051320)
|            1,060.60 |          942,859.65 |   25.4% |     11.46 | :wavy_dash: `get_or_create(ttl: 1ms)` (Unstable with ~305,972.0 iters. Increase `minEpochIterations` to e.g. 3059720)
|              724.54 |        1,380,179.73 |   27.0% |     11.78 | :wavy_dash: `get / pre-populated-cache` (Unstable with ~469,130.4 iters. Increase `minEpochIterations` to e.g. 4691304)
