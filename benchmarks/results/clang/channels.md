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
|               23.42 |       42,697,341.45 |    0.3% |     13.83 | `single-thread / bounded_channel`
|               21.73 |       46,020,687.91 |    0.2% |     13.78 | `single-thread / unbounded_channel`
|              192.03 |        5,207,480.32 |    1.3% |     13.86 | `multi-thread / bounded_channel`
|              208.39 |        4,798,725.84 |    1.7% |     13.71 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          601,386,532 | `single-thread / bounded_channel`
|          645,438,623 | `single-thread / unbounded_channel`
|           71,912,214 | `multi-thread / bounded_channel`
|           67,321,477 | `multi-thread / unbounded_channel`
