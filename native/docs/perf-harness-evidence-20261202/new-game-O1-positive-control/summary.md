# new-game-seed424242 A/B

Headless New Game build time (median of 7 builds per launch). The written state must hash the same in both arms.

Pairs 9 (alternating first arm), warmup 1, valid: true.
Control 339987452d00 /workspace/native-harness-scratch/waffle_parity-O3
Candidate f52adb86532e /workspace/native-harness-scratch/waffle_parity-O1

| Metric | Control median | Candidate median | Median paired delta | 95% CI | A/A envelope | Sign test p | Verdict |
| --- | ---: | ---: | ---: | --- | ---: | ---: | --- |
| new_game_ms (lower better) | 21.29 | 23.54 | 1.895 (8.90%) | 1.670 to 11.65 | 0.6732 | 0.00391 | regressed |
