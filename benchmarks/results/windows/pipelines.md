Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|              μs/MB |                MB/s |    err% |     total | xtd::pipeline throughput
|--------------------:|--------------------:|--------:|----------:|:-------------------------
|              256.68 |            3,895.83 |    1.5% |      6.96 | `data_segment_storage / 1 KB writes`
|              114.41 |            8,740.60 |    1.2% |      6.82 | `data_segment_storage / 2 KB writes`
|               64.69 |           15,458.21 |    0.7% |      6.83 | `data_segment_storage / 4 KB writes`
|               54.19 |           18,452.03 |    4.6% |      7.05 | `data_segment_storage / 8 KB writes`
|               45.12 |           22,161.24 |    3.2% |      7.29 | `data_segment_storage / 16 KB writes`
|               42.95 |           23,284.45 |    0.9% |      6.82 | `data_segment_storage / 32 KB writes`

|   Total Transferred | xtd::pipeline throughput 
|--------------------:|:-------------------------
|            26.21 GB | `data_segment_storage / 1 KB writes`
|            58.51 GB | `data_segment_storage / 2 KB writes`
|           102.76 GB | `data_segment_storage / 4 KB writes`
|           116.06 GB | `data_segment_storage / 8 KB writes`
|           163.77 GB | `data_segment_storage / 16 KB writes`
|           158.18 GB | `data_segment_storage / 32 KB writes`
