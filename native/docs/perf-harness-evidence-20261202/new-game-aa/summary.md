# new-game-seed424242 A/A

Headless New Game build time (median of 7 builds per launch). The written state must hash the same in both arms.

Pairs 9 (alternating first arm), warmup 1, valid: true.
Control 339987452d00 /workspace/native-harness-scratch/waffle_parity-O3
Candidate 339987452d00 /workspace/native-harness-scratch/waffle_parity-O3

| Metric | Control median | Candidate median | Median paired delta | 95% CI | A/A envelope | Sign test p | Verdict |
| --- | ---: | ---: | ---: | --- | ---: | ---: | --- |
| new_game_ms (lower better) | 20.96 | 21.23 | 0.06220 (0.30%) | -0.04380 to 0.6732 | n/a | 1.00 | aa-envelope |
