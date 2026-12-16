Machine Spec:
  CPU model: Intel(R) Core(TM) i5-1035G7 CPU @ 1.20GHz
  CPU cores (physical/logical per socket): 4 / 8
  Memory: 14.4625 GiB total


|            ns/items |             items/s |    err% |     total | xtd::concurrent_cache throughput
|--------------------:|--------------------:|--------:|----------:|:---------------------------------
|               45.35 |       22,051,275.02 |    0.3% |     11.54 | `insert_or_assign`
|               66.57 |       15,022,863.86 |    0.6% |      9.08 | `get_or_create(ttl: 0ms)`
|              538.60 |        1,856,667.67 |    0.2% |     11.47 | `get_or_create(ttl: 1ms)`
|               63.21 |       15,819,971.36 |    0.1% |     11.57 | `get / pre-populated-cache`
