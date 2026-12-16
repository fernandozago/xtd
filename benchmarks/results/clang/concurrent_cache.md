Machine Spec:
  CPU model: Intel(R) Core(TM) i5-1035G7 CPU @ 1.20GHz
  CPU cores (physical/logical per socket): 4 / 8
  Memory: 14.4625 GiB total


|            ns/items |             items/s |    err% |     total | xtd::concurrent_cache throughput
|--------------------:|--------------------:|--------:|----------:|:---------------------------------
|               50.96 |       19,623,340.79 |    0.3% |     11.54 | `insert_or_assign`
|               66.99 |       14,927,340.71 |    0.4% |      9.21 | `get_or_create(ttl: 0ms)`
|              527.15 |        1,896,975.95 |    0.2% |     11.50 | `get_or_create(ttl: 1ms)`
|               68.64 |       14,569,181.39 |    0.2% |     11.57 | `get / pre-populated-cache`
