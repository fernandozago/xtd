Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|             ns/item |              item/s |    err% |     total | xtd::channel throughput
|--------------------:|--------------------:|--------:|----------:|:------------------------
|               37.91 |       26,378,982.40 |    0.6% |     13.59 | `single-thread / bounded_channel`
|               38.61 |       25,899,841.79 |    0.4% |     13.59 | `single-thread / unbounded_channel`
|              116.82 |        8,559,830.32 |    1.0% |     13.70 | `multi-thread / bounded_channel`
|              114.93 |        8,701,025.57 |    0.8% |     13.69 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          359,764,742 | `single-thread / bounded_channel`
|          353,457,526 | `single-thread / unbounded_channel`
|          118,163,548 | `multi-thread / bounded_channel`
|          119,720,456 | `multi-thread / unbounded_channel`
