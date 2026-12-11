# Follow-up PM mapping audit

After integrating upstream 1.0.6, audit disputed mappings and PR #16 review findings independently of the merge.

## Evidence
Compare ZenStates-Core, ZenTimings, LibreHardwareMonitor, RyzenAdj, ryzen_smu, upstream TuxTimings, issue dumps and controlled PM Profiler captures. Record exact revisions, offsets, units, table version/size, CPU topology and evidence. Shared ancestry is not independent confirmation. Synthetic fixtures validate decoding, not sensor identity.

## Confidence and presentation
Evaluate adding REJECTED alongside CONFIRMED, SOURCE_DOCUMENTED, CANDIDATE and CONFLICTED. Keep rejected mappings as research evidence only. Restrict ordinary unverified display to explicitly permitted legacy mappings; conflicts and rejected mappings must not feed trusted telemetry or calculations.

## Regression cases
- Raphael UCLK/MCLK with unequal 2:1 clocks; VDDP and VSOC offsets.
- Vermeer PPT index 1, Vermeer/Matisse IOD index 11, Granite 0x620105 VDDP index 269: investigate likely misidentification.
- Rembrandt 0x450005 against issue #10 dump.
- Temporarily zero core lanes, fused slots, physical-core count mismatch and stable identity.
- Explicit legacy fallback version gate and rejected mapping exclusion.
- UMC ratio authority despite incorrect PM MCLK; DDR4 versus DDR5 field availability.
- Preserve all existing decoder/SPD regression coverage; explain any changed expectations rather than weakening tests to pass.

Complete upstream integration first. Record unresolved evidence and hardware-validation limits before promoting the result to PR #16. Keep experimental fork-main GUI and profiler features outside the PR.
