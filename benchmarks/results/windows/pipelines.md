Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              177.80 |            5,624.33 |    1.3% |      6.79 | `1 KB writes`
|              108.28 |            9,234.91 |    1.2% |      6.71 | `2 KB writes`
|               63.32 |           15,791.98 |    0.8% |      6.83 | `4 KB writes`
|               54.78 |           18,253.62 |    0.8% |      6.87 | `8 KB writes`
|               49.21 |           20,320.00 |    1.2% |      6.86 | `16 KB writes`
|               46.36 |           21,571.56 |    0.9% |      6.87 | `32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            37.24 GB | `1 KB writes`
|            60.33 GB | `2 KB writes`
|           105.44 GB | `4 KB writes`
|           123.32 GB | `8 KB writes`
|           137.51 GB | `16 KB writes`
|           147.33 GB | `32 KB writes`
