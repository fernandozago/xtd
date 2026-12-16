Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              174.78 |            5,721.44 |    1.0% |      6.82 | `1 KB writes`
|              105.44 |            9,484.31 |    1.0% |      6.85 | `2 KB writes`
|               65.39 |           15,292.09 |    0.8% |      6.86 | `4 KB writes`
|               56.21 |           17,791.90 |    1.2% |      6.95 | `8 KB writes`
|               48.69 |           20,538.18 |    3.0% |      7.03 | `16 KB writes`
|               44.00 |           22,728.02 |    0.5% |      6.85 | `32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            38.13 GB | `1 KB writes`
|            63.06 GB | `2 KB writes`
|           102.81 GB | `4 KB writes`
|           121.42 GB | `8 KB writes`
|           146.33 GB | `16 KB writes`
|           155.19 GB | `32 KB writes`
