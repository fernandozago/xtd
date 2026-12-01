Machine Spec:
  CPU model: AMD Ryzen 7 3700X 8-Core Processor
  Logical CPUs: 16
  Memory: 31.914 GiB total


|             ns/item |              item/s |    err% |     total | xtd::channel throughput
|--------------------:|--------------------:|--------:|----------:|:------------------------
|               37.81 |       26,450,363.78 |    1.0% |     13.51 | `single-thread / bounded_channel`
|               38.07 |       26,263,983.36 |    0.9% |     13.60 | `single-thread / unbounded_channel`
|              117.43 |        8,516,011.17 |    1.9% |     13.73 | `multi-thread / bounded_channel`
|              102.06 |        9,797,709.31 |    1.2% |     13.86 | `multi-thread / unbounded_channel`

| Total Items Enqueued | xtd::channel throughput
|---------------------:|:-----------------------
|          360,087,166 | `single-thread / bounded_channel`
|          357,942,461 | `single-thread / unbounded_channel`
|          117,382,507 | `multi-thread / bounded_channel`
|          136,549,711 | `multi-thread / unbounded_channel`
