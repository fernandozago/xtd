Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|             ns/item |              item/s |    err% |     total | xtd::channel throughput
|--------------------:|--------------------:|--------:|----------:|:------------------------
|               36.10 |       27,697,427.27 |    0.4% |     13.58 | `single-thread / bounded_channel`
|               36.47 |       27,418,414.67 |    0.3% |     13.49 | `single-thread / unbounded_channel`
|              130.27 |        7,676,500.04 |    1.5% |     13.77 | `multi-thread / bounded_channel`
|              129.59 |        7,716,610.31 |    1.4% |     13.64 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          376,967,448 | `single-thread / bounded_channel`
|          370,079,136 | `single-thread / unbounded_channel`
|          106,926,177 | `multi-thread / bounded_channel`
|          106,504,657 | `multi-thread / unbounded_channel`
