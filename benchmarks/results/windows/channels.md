Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor             
  Logical CPUs: 16
  Memory: 31.914 GiB total


|             ns/item |              item/s |    err% |     total | xtd::channel throughput
|--------------------:|--------------------:|--------:|----------:|:------------------------
|               34.60 |       28,902,189.55 |    2.7% |     13.64 | `single-thread / bounded_channel`
|               34.60 |       28,900,295.55 |    0.5% |     13.46 | `single-thread / unbounded_channel`
|              125.64 |        7,959,262.13 |    2.1% |     14.05 | `multi-thread / bounded_channel`
|              163.37 |        6,121,115.15 |    1.6% |     13.57 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          383,350,469 | `single-thread / bounded_channel`
|          388,840,952 | `single-thread / unbounded_channel`
|          110,711,576 | `multi-thread / bounded_channel`
|           84,164,538 | `multi-thread / unbounded_channel`
