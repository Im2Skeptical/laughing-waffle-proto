# forecast-seed424242 A/A

Same forecast workload from a native New Game on the Phase A browser seed. Native ends at its own terminal second, not the browser's 6138.

Pairs 5 (alternating first arm), warmup 1, valid: true.
Control 339987452d00 /workspace/native-harness-scratch/waffle_parity-O3
Candidate 339987452d00 /workspace/native-harness-scratch/waffle_parity-O3

| Metric | Control median | Candidate median | Median paired delta | 95% CI | A/A envelope | Sign test p | Verdict |
| --- | ---: | ---: | ---: | --- | ---: | ---: | --- |
| forecast_us_per_sim_s (lower better) | 16.40 | 16.15 | -0.5759 (-3.51%) | -1.390 to 0.4746 | n/a | 0.375 | aa-envelope |
| restore_p95_ms (lower better) | 1.059 | 1.020 | -0.03532 (-3.34%) | -0.07736 to -0.005277 | n/a | 0.0625 | aa-envelope |
