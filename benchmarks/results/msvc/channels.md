Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|             ns/item |              item/s |    err% |     total | xtd::channel throughput
|--------------------:|--------------------:|--------:|----------:|:------------------------
|               35.30 |       28,329,351.41 |    2.0% |     13.81 | `single-thread / bounded_channel`
|               36.16 |       27,658,233.43 |    2.0% |     13.70 | `single-thread / unbounded_channel`
|              124.64 |        8,022,857.55 |    1.5% |     13.83 | `multi-thread / bounded_channel`
|              122.45 |        8,166,534.47 |    3.2% |     13.59 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          384,221,840 | `single-thread / bounded_channel`
|          373,440,150 | `single-thread / unbounded_channel`
|          111,333,671 | `multi-thread / bounded_channel`
|          112,823,870 | `multi-thread / unbounded_channel`
