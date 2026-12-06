# EEME30001 supplementary test records

These files accompany the six-page technical report for the F28379D LaunchPad PWM indicator. The report gives the test methods and findings. This branch preserves the supporting captures, logs and derived results.

| Report location | Test | Records |
|---|---|---|
| Page 3, E1 | Constant output and the bright-to-dark interval | [Capture log](E1/constant.log) |
| Page 3, E2 | Triangle and Breathing at 75% peak and Medium speed, with three additional cases | [Acquisition log](E2/wave.log), [derived results](E2/fade-results.txt), [Triangle CSV](E2/triangle75medium.csv), [Breathing CSV](E2/breathing75medium.csv), [additional CSVs](E2/) |
| Page 4, E3 | 5 ms software update intervals in SCI-A internal loopback | [Timing log](E3/timing.log), [individual intervals](E3/intervals.csv), [summary](E3/results.txt) |
| Page 5, D1 | Controlled PWM driver repair, revert and restoration | [Repair](D1/repair.log), [Revert](D1/revert.log), [Restoration](D1/restore.log) |
| Page 6, Table 3 | Exit delay and skipped steps under physical USB serial traffic | [Capture log](USB/capture.txt), [summary](USB/results.txt) |

E1–E3 and the USB tests used the V6 CPU1_RAM build from source commit `37bab4c`. The three D1 builds use `ca55c72`, `c32ddd7` and `a363d35`, respectively. In the D1 logs, the `tail` field provides the timestamps needed to order the pulses chronologically by their rising edges.
