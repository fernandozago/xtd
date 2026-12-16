Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|            ns/items |             items/s |    err% |     total | xtd::concurrent_cache throughput
|--------------------:|--------------------:|--------:|----------:|:---------------------------------
|              762.01 |        1,312,314.01 |   25.7% |     11.72 | :wavy_dash: `insert_or_assign` (Unstable with ~450,760.8 iters. Increase `minEpochIterations` to e.g. 4507608)
|              720.05 |        1,388,799.69 |   29.7% |     10.65 | :wavy_dash: `get_or_create(ttl: 0ms)` (Unstable with ~414,315.3 iters. Increase `minEpochIterations` to e.g. 4143153)
|            1,051.36 |          951,149.08 |   19.4% |     11.54 | :wavy_dash: `get_or_create(ttl: 1ms)` (Unstable with ~322,876.9 iters. Increase `minEpochIterations` to e.g. 3228769)
|              721.34 |        1,386,299.72 |   22.1% |     11.97 | :wavy_dash: `get / pre-populated-cache` (Unstable with ~485,686.1 iters. Increase `minEpochIterations` to e.g. 4856861)
