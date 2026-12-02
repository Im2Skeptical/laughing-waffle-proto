# forecast-seed1 A/B

Headless forecast throughput (unveil speed) and loaded restore cost (scrub cost) from the seed-1 opening fixture.

Pairs 9 (alternating first arm), warmup 1, valid: true.
Control 339987452d00 /workspace/native-harness-scratch/waffle_parity-O3
Candidate f52adb86532e /workspace/native-harness-scratch/waffle_parity-O1

| Metric | Control median | Candidate median | Median paired delta | 95% CI | A/A envelope | Sign test p | Verdict |
| --- | ---: | ---: | ---: | --- | ---: | ---: | --- |
| forecast_us_per_sim_s (lower better) | 18.91 | 20.87 | 1.871 (9.90%) | 0.5314 to 2.994 | 2.166 | 0.00391 | inconclusive |
| restore_p95_ms (lower better) | 1.061 | 1.190 | 0.1394 (13.14%) | 0.1121 to 0.2453 | 0.05743 | 0.0391 | regressed |
| restore_p50_ms (lower better) | 0.5917 | 0.6460 | 0.05752 (9.72%) | 0.04383 to 0.08949 | 0.03469 | 0.00391 | regressed |
