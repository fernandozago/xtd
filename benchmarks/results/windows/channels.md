Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|             ns/item |              item/s |    err% |     total | xtd::channel throughput
|--------------------:|--------------------:|--------:|----------:|:------------------------
|               39.21 |       25,505,080.78 |    0.7% |     13.63 | `single-thread / bounded_channel`
|               39.08 |       25,588,432.95 |    0.5% |     13.59 | `single-thread / unbounded_channel`
|              135.00 |        7,407,605.21 |    2.8% |     13.89 | `multi-thread / bounded_channel`
|              115.90 |        8,628,378.74 |    0.9% |     13.73 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          348,460,700 | `single-thread / bounded_channel`
|          348,706,317 | `single-thread / unbounded_channel`
|          103,827,692 | `multi-thread / bounded_channel`
|          119,759,354 | `multi-thread / unbounded_channel`
