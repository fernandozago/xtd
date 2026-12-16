Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              188.48 |            5,305.52 |    1.0% |      6.70 | `1 KB writes`
|              112.07 |            8,923.00 |    1.2% |      6.86 | `2 KB writes`
|               67.34 |           14,851.10 |    0.4% |      6.90 | `4 KB writes`
|               54.65 |           18,297.34 |    0.8% |      6.95 | `8 KB writes`
|               46.22 |           21,634.78 |    1.4% |      6.92 | `16 KB writes`
|               44.74 |           22,348.93 |    0.6% |      6.88 | `32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            34.72 GB | `1 KB writes`
|            59.75 GB | `2 KB writes`
|           100.19 GB | `4 KB writes`
|           123.78 GB | `8 KB writes`
|           147.15 GB | `16 KB writes`
|           152.72 GB | `32 KB writes`
