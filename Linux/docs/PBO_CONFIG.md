# PBO configuration: read-only evidence registry

| Platform / PM version | Source | Field | Confidence / policy |
|---|---|---|---|
| Granite Ridge, 0x00620205, 16 cores, 2 CCDs | RSMU 0xD5 | Per-core CO | Live validated |
| 0x00620205 | PM 445–460 | Configured Fmax | Live validated |
| 0x00620205, 613 words | PM 609–610 | Possible CCD boost ceilings | Developer-only; +200 MHz response verified, exact semantics not established |
| Same validated topology | RSMU 0x6D | PBO Scalar float32 1..10 | Live validated at 1x and 2x |
| Same validated topology | RSMU 0x6E | Boost limit, integer MHz | Live validated at 5750 and 5950 MHz |
| Same validated topology | RSMU 0x84 | Curve Shaper | Live validated with zero, positive and negative margins |

Sources: ZenStates-Core Hardware/Smu/Settings/Zen5Settings.cs inherits Zen4Settings.cs; GetPBOScalar.cs, GetBoostLimitFrequency.cs, GetCurveShaperMargin.cs, SetCurveShaperMargin.cs. CO and Fmax also documented in RyzenSMUDebug-LINUX.

## Live validation: 9950X, SMU 98.86.0, PM 0x00620205

- 0x6D: 0x3f800000 -> 1x; 0x40000000 -> 2x.
- 0x6E: 0x1676 -> 5750 MHz; 0x173e -> 5950 MHz.
- 0x84 zero: 0,1,2,3,4,0.
- 0x84 positive: 0x03020100, 0x06050401, 0x09080702, 3, 4, 0.
- 0x84 negative: 0x0000ff00, 1, 2, 3, 4, 0.
- Curve Shaper: low 7 bits = frequency tier; bytes 1,2,3 = signed low/medium/high temperature margins. Negative -1 observed in byte 1.
- PM 609/610: ~5.725/5.450 at stock boost, ~5.925/5.650 at +200 MHz.

All validated GETs read at startup and explicit refresh. Raw responses printed
on explicit Developer refresh. No setters, arbitrary command scanning, family
fallback or inference of BIOS mode from matching CO values. The mailbox mutex
serializes this application's requests, not other processes using the driver.
PBO mode, independent stock Fmax and override getter remain unknown.

## Next validation batch
- RSMU 0xDC (GetPboFusedPowerLimit), 0xDB (GetPboFusedVrmVddTdcCurrent), 0xD9 (GetPboFusedVrmSocTdcCurrent): ZenStates-Core Zen4Settings / GetPboFusedLimits, inherited by Zen5Settings. Zero input. Exact existing platform gate; explicit refresh in Developer Mode only. Raw decimal and hex args[0], no unit conversion until validated. Abort on first failed request. No console output.
- CPPC sysfs: amd_pstate_prefcore_ranking, amd_pstate_highest_perf, fallback acpi_cppc/highest_perf. Abstract units; no synthetic ordinal ranking, no MHz. Contiguous 16-core/two-L3 topology only for initial implementation, reject disagreement among SMT siblings.

## Fused limit observation on 9950X

0xDC returned 225000, 0xDB returned 160000 and 0xD9 returned 200000.
PPT and VDD TDC are now displayed as 225 W and 160 A in CPU / Fused Limits,
using the documented milli-unit interpretation. Fused PPT is not necessarily
identical to the default active BIOS PPT. SoC TDC remains a raw developer-only
field pending verification of its meaning. All three getters are sampled at
startup and explicit PBO refresh, never in the live timer. No console output.

CPU displays current, active limit and fused limit in one grid; EDC and thermal fused limits are N/A until a source is established. Utilization is retained in current-value tooltips. SoC TDC remains developer-only raw data.

CPU grid now distinguishes VDD TDC and SoC TDC. SoC TDC current, active limit and fused limit remain N/A; raw 0xD9 remains developer-only. Separate SVI3 rail table consumes documented V/I fields through the existing PM decoder; power is estimated V×I, never substituted for TDC. Missing fields remain N/A.

The raw 0xD9 response is shown only in Developer Mode in the SoC TDC / Fused Limit table cell, not as a separate row. Normal mode shows N/A pending validation.

## SVI3 dump verification (0x620205 only)
Two 480-sample profiles (default and +200 MHz PBO) show exact equality of float values at 20/51, 21/56, 22/61 in all 960 samples. V×I correlation with native power exceeds 0.999997 for each rail in both profiles; MISC current index 60 correlates with native power at >0.9999999999 after multiplication by index 59 voltage. Index 62 ranges 43–48 C but VRM identity remains a candidate. Use native power when mapped, calculated fallback elsewhere. CCD 609/610 move from 5725/5450 to 5925/5650 MHz, remain developer-only ceiling candidates; default peak clocks match, PBO observed peak clocks are lower (5825/5577.5 MHz).

Developer-only CPU research grid shows raw PM[599..608] pairs and PM[62] at the live refresh cadence. No new mailbox calls; exact 0x620205 / 613-word gate. Lane semantics and units remain unverified.

CPU CCD Telemetry aggregates max core clock, sum of measured core power, average C0 and CC6, and CCD-local temperature for the established 16-core 0x620205 layout. The power sum excludes unmeasured CCD infrastructure power. Raw research lanes remain Developer Mode only. No new mailbox commands.
