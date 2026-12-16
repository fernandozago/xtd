Machine Spec:
  CPU model: Intel(R) Core(TM) i5-1035G7 CPU @ 1.20GHz
  CPU cores (physical/logical per socket): 4 / 8
  Memory: 14.4625 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              297.51 |            3,361.21 |    2.1% |      6.90 | `1 KB writes`
|              179.07 |            5,584.38 |    1.7% |      6.96 | `2 KB writes`
|              117.94 |            8,479.06 |    0.7% |      6.93 | `4 KB writes`
|               90.84 |           11,008.61 |    3.2% |      7.03 | `8 KB writes`
|               76.02 |           13,154.85 |    0.4% |      6.86 | `16 KB writes`
|               81.07 |           12,335.41 |    2.0% |      6.92 | `32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            22.53 GB | `1 KB writes`
|            38.28 GB | `2 KB writes`
|            57.51 GB | `4 KB writes`
|            76.09 GB | `8 KB writes`
|            90.01 GB | `16 KB writes`
|            83.10 GB | `32 KB writes`
