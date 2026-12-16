Machine Spec:
  CPU model: Intel(R) Core(TM) i5-1035G7 CPU @ 1.20GHz
  CPU cores (physical/logical per socket): 4 / 8
  Memory: 14.4625 GiB total

Warning, results might be unstable:
* CPU frequency scaling enabled: CPU 0 between 400.0 and 3,700.0 MHz
* Turbo is enabled, CPU frequency will fluctuate

Recommendations
* Use 'pyperf system tune' before benchmarking. See https://github.com/psf/pyperf

|             ns/item |              item/s |    err% |     total | xtd::channel throughput
|--------------------:|--------------------:|--------:|----------:|:------------------------
|               16.11 |       62,081,794.46 |    0.2% |     13.70 | `single-thread / bounded_channel`
|               15.52 |       64,446,154.30 |    0.4% |     13.73 | `single-thread / unbounded_channel`
|              189.17 |        5,286,212.54 |    1.7% |     13.78 | `multi-thread / bounded_channel`
|              180.23 |        5,548,565.99 |    2.3% |     13.91 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          858,566,207 | `single-thread / bounded_channel`
|          896,513,312 | `single-thread / unbounded_channel`
|           74,539,668 | `multi-thread / bounded_channel`
|           78,318,535 | `multi-thread / unbounded_channel`
