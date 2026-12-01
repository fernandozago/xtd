Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|             ns/item |              item/s |    err% |     total | xtd::channel throughput
|--------------------:|--------------------:|--------:|----------:|:------------------------
|               37.68 |       26,540,974.39 |    0.8% |     13.60 | `single-thread / bounded_channel`
|               39.11 |       25,566,693.43 |    0.5% |     13.66 | `single-thread / unbounded_channel`
|              136.03 |        7,351,307.78 |    4.7% |     14.02 | `multi-thread / bounded_channel`
|              130.31 |        7,673,849.44 |    2.6% |     13.55 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          361,568,897 | `single-thread / bounded_channel`
|          348,719,031 | `single-thread / unbounded_channel`
|          101,410,285 | `multi-thread / bounded_channel`
|          103,525,454 | `multi-thread / unbounded_channel`
