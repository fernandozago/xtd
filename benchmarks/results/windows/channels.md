Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|             ns/item |              item/s |    err% |     total | xtd::channel throughput
|--------------------:|--------------------:|--------:|----------:|:------------------------
|               40.75 |       24,541,246.29 |    1.4% |     13.49 | `single-thread / bounded_channel`
|               39.82 |       25,110,606.86 |    0.8% |     13.53 | `single-thread / unbounded_channel`
|              122.42 |        8,168,513.81 |    1.5% |     13.84 | `multi-thread / bounded_channel`
|              122.44 |        8,167,539.35 |    2.7% |     13.46 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          324,828,331 | `single-thread / bounded_channel`
|          335,964,556 | `single-thread / unbounded_channel`
|          113,489,527 | `multi-thread / bounded_channel`
|          110,869,205 | `multi-thread / unbounded_channel`
