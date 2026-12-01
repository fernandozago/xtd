Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              221.36 |            4,517.57 |    1.6% |      6.80 | `1 KB writes`
|              118.69 |            8,425.15 |    2.2% |      7.04 | `2 KB writes`
|               70.31 |           14,221.84 |    1.1% |      6.86 | `4 KB writes`
|               53.48 |           18,699.75 |    2.2% |      6.75 | `8 KB writes`
|               42.66 |           23,443.42 |    1.0% |      6.91 | `16 KB writes`
|               35.69 |           28,022.16 |    2.0% |      7.00 | `32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            30.19 GB | `1 KB writes`
|            56.68 GB | `2 KB writes`
|            95.64 GB | `4 KB writes`
|           123.49 GB | `8 KB writes`
|           159.77 GB | `16 KB writes`
|           193.53 GB | `32 KB writes`
