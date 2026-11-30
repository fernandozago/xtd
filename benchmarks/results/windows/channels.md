Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|             ns/item |              item/s |    err% |     total | xtd::channel throughput
|--------------------:|--------------------:|--------:|----------:|:------------------------
|               37.73 |       26,505,933.91 |    0.3% |     13.60 | `single-thread / bounded_channel`
|               38.35 |       26,076,326.88 |    0.5% |     13.58 | `single-thread / unbounded_channel`
|              128.02 |        7,811,487.63 |    1.3% |     13.78 | `multi-thread / bounded_channel`
|              121.58 |        8,225,251.65 |    1.6% |     13.87 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          360,898,691 | `single-thread / bounded_channel`
|          354,370,398 | `single-thread / unbounded_channel`
|          109,040,075 | `multi-thread / bounded_channel`
|          114,979,967 | `multi-thread / unbounded_channel`
