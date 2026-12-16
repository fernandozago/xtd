Machine Spec:
  CPU model: Intel(R) Core(TM) i5-1035G7 CPU @ 1.20GHz
  CPU cores (physical/logical per socket): 4 / 8
  Memory: 14.4625 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              303.67 |            3,293.04 |    1.2% |      6.91 | `1 KB writes`
|              183.28 |            5,456.17 |    1.7% |      6.88 | `2 KB writes`
|              122.35 |            8,173.18 |    0.5% |      6.92 | `4 KB writes`
|               96.44 |           10,369.54 |    1.2% |      6.94 | `8 KB writes`
|               85.29 |           11,724.73 |    1.3% |      6.91 | `16 KB writes`
|               87.20 |           11,468.53 |    2.0% |      6.93 | `32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            22.24 GB | `1 KB writes`
|            37.02 GB | `2 KB writes`
|            55.51 GB | `4 KB writes`
|            71.19 GB | `8 KB writes`
|            80.86 GB | `16 KB writes`
|            77.84 GB | `32 KB writes`
