Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|            ns/items |             items/s |    err% |     total | xtd::concurrent_cache throughput
|--------------------:|--------------------:|--------:|----------:|:---------------------------------
|              780.81 |        1,280,718.82 |   22.9% |     11.79 | :wavy_dash: `insert_or_assign` (Unstable with ~462,729.9 iters. Increase `minEpochIterations` to e.g. 4627299)
|              709.04 |        1,410,362.01 |   27.3% |     10.79 | :wavy_dash: `get_or_create(ttl: 0ms)` (Unstable with ~432,180.5 iters. Increase `minEpochIterations` to e.g. 4321805)
|            1,060.68 |          942,793.73 |   20.1% |     11.57 | :wavy_dash: `get_or_create(ttl: 1ms)` (Unstable with ~311,815.3 iters. Increase `minEpochIterations` to e.g. 3118153)
|              661.74 |        1,511,172.47 |   26.4% |     11.56 | :wavy_dash: `get / pre-populated-cache` (Unstable with ~472,739.5 iters. Increase `minEpochIterations` to e.g. 4727395)
