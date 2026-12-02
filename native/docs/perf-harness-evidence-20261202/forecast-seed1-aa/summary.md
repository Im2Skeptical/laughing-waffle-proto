# forecast-seed1 A/A

Headless forecast throughput (unveil speed) and loaded restore cost (scrub cost) from the seed-1 opening fixture.

Pairs 9 (alternating first arm), warmup 1, valid: true.
Control 339987452d00 /workspace/native-harness-scratch/waffle_parity-O3
Candidate 339987452d00 /workspace/native-harness-scratch/waffle_parity-O3

| Metric | Control median | Candidate median | Median paired delta | 95% CI | A/A envelope | Sign test p | Verdict |
| --- | ---: | ---: | ---: | --- | ---: | ---: | --- |
| forecast_us_per_sim_s (lower better) | 18.39 | 18.61 | 0.5933 (3.23%) | -0.7387 to 2.166 | n/a | 0.508 | aa-envelope |
| restore_p95_ms (lower better) | 1.063 | 1.060 | 0.002009 (0.19%) | -0.05743 to 0.05201 | n/a | 1.00 | aa-envelope |
| restore_p50_ms (lower better) | 0.5874 | 0.5732 | 0.001170 (0.20%) | -0.03469 to 0.02524 | n/a | 1.00 | aa-envelope |
