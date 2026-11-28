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
