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
|               17.31 |       57,754,739.00 |    0.2% |     13.73 | `single-thread / bounded_channel`
|               16.12 |       62,031,303.44 |    0.2% |     13.74 | `single-thread / unbounded_channel`
|              202.68 |        4,933,931.24 |    1.3% |     13.80 | `multi-thread / bounded_channel`
|              190.23 |        5,256,717.89 |    0.8% |     13.81 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          804,422,161 | `single-thread / bounded_channel`
|          863,146,106 | `single-thread / unbounded_channel`
|           70,609,367 | `multi-thread / bounded_channel`
|           73,595,793 | `multi-thread / unbounded_channel`
