<h1 align="center">TuxTimings</h1>

<p align="center">AMD Ryzen memory timings, hardware monitoring and SMU diagnostics for Linux.</p>

## About this fork

This repository is an extended fork of [Death4two/TuxTimings](https://github.com/Death4two/TuxTimings), the original Linux application inspired by ZenTimings. Full credit goes to the original author and the projects listed below.

The fork is maintained by [kopavel](https://github.com/kopavel), with a focus on accurate hardware decoding, broader AMD Ryzen telemetry coverage, improved diagnostics and a more configurable GTK4 interface. Development changes are available on this repository's `main` branch; selected improvements may also be contributed upstream.

## Features

The application combines the original memory timing and benchmarking functionality with the following areas of extended development in this fork:

| Area | Capabilities |
| --- | --- |
| Memory | DDR5 timings, channel and DIMM identification, controller configuration and electrical settings |
| SPD | DDR5 module identification and JEDEC, XMP 3.0 and EXPO profile decoding |
| CPU monitoring | SMU telemetry, clocks, voltages, temperatures, power, per-core readings and C-state residency where supported |
| PBO | PPT/TDC/EDC and thermal limits, Curve Optimizer, Curve Shaper, scalar, boost limits and CPPC information where available |
| Board sensors | Linux hwmon fan readings, connector labels and extended controller diagnostics |
| Appearance | System, Light, Dark, TuxTimings (Original) and TuxTimings Green themes |
| Diagnostics | Configurable System Report, raw Debug Info, Developer Mode and PM Profiler |
| Build and validation | Version and Git revision identification, decoder regression tests and packaging from the current checkout |

Hardware-dependent features are not guaranteed on every CPU, firmware or motherboard. Unsupported readings are not inferred from unrelated PM Table layouts.

## Screenshots

**Zen 5 / DDR5 memory timings**

<img src="screenshot.png" alt="DDR5 timings" width="720">

**DDR5 controller configuration and electrical settings**

<img src="screenshot-ddr5-config.png" alt="DDR5 electrical settings" width="720">

**DDR5 SPD contents with JEDEC / XMP 3.0 / EXPO profiles**

<img src="screenshot-spd.png" alt="SPD profiles" width="720">

**CPU monitoring, voltages, temperatures and fan labels**

<img src="screenshot-cpu.png" alt="CPU monitoring" width="720">

**PBO**

<img src="screenshot-pbo.png" alt="PBO" width="720">

## CPU support

- **Zen 5 Granite Ridge (Ryzen 9000, AM5):** primary development and testing platform, including Ryzen 9 9950X.
- **Zen 4 Raphael (Ryzen 7000, AM5):** extended telemetry mapping for PM Table version `0x00540104`, based on community profiling data from a Ryzen 7 7700. Some readings still require independent verification.
- **Other Zen families:** the registry includes mappings for multiple generations, including Vermeer, Cezanne, Matisse, Renoir and Raven Ridge. Coverage varies by exact PM Table version and available hardware validation.

The decoder selects layouts by exact PM Table version. Documented and confirmed fields are used for normal telemetry; candidate mappings may be shown separately with an asterisk; conflicting and rejected mappings are diagnostic-only. An unknown layout can still be investigated using raw diagnostics.

## Appearance and preferences

Open **Appearance** in the application menu to select System, Light, Dark, TuxTimings (Original) or TuxTimings Green. System follows the GTK desktop settings.

Theme, Developer Mode and System Report section selections are saved in `~/.config/TuxTimings/settings.ini` (or under `XDG_CONFIG_HOME` when available). The application uses the invoking user's identity for preferences when launched through sudo or pkexec.

## Diagnostics and reporting

| Menu item | Purpose |
| --- | --- |
| **System Report** | Share decoded system information, DRAM timings and electrical settings, SPD profiles, CPU/PBO configuration and operating voltages. Live Telemetry is optional and disabled by default. Select the desired sections and choose Generate Report. |
| **Debug Info** | Investigate hardware detection and decoding using raw PM Table data, AOD information, memory-controller data and hwmon diagnostics. |
| **Developer Mode** | Inspect PM Table details and explicitly marked unverified research candidates in the relevant tabs. |
| **PM Profiler** | Collect time-series PM Table snapshots under controlled CPU load to investigate undocumented or conflicting mappings. |

### PM Profiler

The profiler is a diagnostic tool for improving CPU support, rather than a general performance benchmark. It collects raw PM Table snapshots during an idle baseline, controlled CPU load and cooldown phases, including individual physical-core tests. Independent Linux hwmon temperature readings help correlate raw values with observed CPU behaviour.

The profiler includes temperature checks, cooldown handling and a sampling watchdog. It intentionally generates CPU load, so ensure adequate cooling and avoid running it alongside other heavy workloads. Duration depends on CPU topology and cooldown time. Profiling can be cancelled from the application.

Run the profiler when investigating a new or incomplete PM Table mapping, or when requested for a specific issue. A full profiling run is not necessary for ordinary bug reports.

## Reporting issues

Please report issues specific to this fork in [kopavel/TuxTimings Issues](https://github.com/kopavel/TuxTimings/issues), rather than in the upstream repository.

Include the CPU, motherboard, Linux distribution and kernel version, the application build identity, and a description of the unexpected behaviour. Attach a System Report or Debug Info report as appropriate. For missing or incorrect PM Table readings, a profiler report may be useful after initial investigation. Review reports before posting them publicly.

## Documentation

- [PM Table indices reference](Linux/docs/PM_TABLE_INDICES.md)
- [Consolidated SMU PM Table layout map](Linux/docs/SMU_PM_TABLE_MAP.md)
- [Third-party code provenance](Linux/PROVENANCE.md)

## Prerequisites

- **[ryzen_smu](https://github.com/amkillam/ryzen_smu/)** kernel module — required for all readings. Install it separately; TuxTimings will load/unload it automatically if present.
- **GTK4 runtime** — needed to run the application  
  - Arch: `gtk4`  
  - Debian/Ubuntu: `libgtk-4-1`

> If building manually: also install `gcc`, `make`, `pkg-config`, GTK4 development headers, and GMP headers (Pi benchmark).  
> - Arch: `gtk4` + `gmp`  
> - Debian/Ubuntu: `libgtk-4-dev` + `libgmp-dev`

> **Note:** TuxTimings automatically loads `ryzen_smu` and `aod_voltages` on startup and unloads only modules it loaded itself on exit. No manual `modprobe` is needed.

## Fan speeds & board sensors

TuxTimings reads fans from standard Linux hwmon (`/sys/class/hwmon`): any
distro-shipped board-sensor driver that binds (`nct6775`, `it87`, `w83627hf`,
`f71882fg`, …) shows up automatically, and the GPU cooler fan is read from
`amdgpu`. Fan connector names (`CPU_FAN`, `SYS_FAN1`, …) are taken from the
kernel's `fan<N>_label` when present, otherwise from the standard
`label fanN "…"` entries of `/etc/sensors3.conf` / `/etc/sensors.d/` — the
same configuration the `sensors` CLI uses.

On some recent motherboards (e.g. Gigabyte AM5) the BIOS restricts the
sensor chip's I/O ports to SMM-only access, so no in-kernel driver can
probe it and the Fans row correctly shows N/A. Owners of such boards can
optionally use the community-maintained out-of-tree
[`it87` driver](https://github.com/frankcrawford/it87) (GPL, built and
installed per that project's own README), whose sensor-config installer
also provides the fan names — TuxTimings picks both up with no extra
setup. Nothing in TuxTimings depends on that driver; it is mentioned
here only as a known workaround for BIOS-gated boards.

## Installing

Clone this fork before using the installation or build commands below:

```bash
git clone https://github.com/kopavel/TuxTimings.git
cd TuxTimings
```


### Arch Linux / CachyOS (recommended)

Install `ryzen_smu` first, then build and install TuxTimings:

```bash
yay -S ryzen_smu-dkms-git
makepkg -si
```

This uses the included PKGBUILD to build and install via pacman. The `aod-voltages` kernel module (for memory voltage readings) is bundled and built automatically via DKMS. Uninstall with `sudo pacman -R tuxtimings`.

### Ubuntu / Debian

```bash
sudo apt update

# Runtime deps (needed to run/install the .deb)
# Debian 13+ / Ubuntu 24.04+ (older releases: use policykit-1)
sudo apt install -y libgtk-4-1 libgmp10 pkexec dmidecode kmod

# Build deps (only needed if building from source / creating the .deb)
sudo apt install -y build-essential pkg-config libgtk-4-dev libgmp-dev

./install.sh --deb
sudo apt install ./tuxtimings_*.deb
```

The `.deb` contains the application only. For the memory voltage and kernel-mode benchmark modules, use `./install.sh` with DKMS and matching kernel headers.

### Any Linux (direct install)

```bash
./install.sh
```

Builds from source and installs to `/opt/TuxTimings/` with a launcher at `/usr/bin/tuxtimings`, polkit policy, desktop file, and icon. Root privileges are requested automatically via sudo.

### Uninstall (direct install)

```bash
./install.sh --uninstall
```

## Updating

### From a git clone (recommended)

For a normal non-destructive update of an existing checkout of this fork:

```bash
git switch main
git pull --ff-only
make -C Linux -j$(nproc)
sudo ./Linux/tuxtimings
```

If you prefer the repository's reset-and-reinstall workflow:

```bash
./update.sh
./install.sh          # or: ./install.sh --deb
```

Notes:
- `./update.sh` force-updates tracked repo files to match the latest `origin/main` (overwrites local edits).
- By default it also removes untracked files/dirs (build artifacts, local `.deb` output, etc).
- Add `--keep-untracked` to preserve untracked files/dirs.

### Stable builds (tags / releases)

For a reproducible/stable build, download the source files from the latest stable release.

## Building without installing

```bash
make -C Linux -j$(nproc)
make -C Linux test
sudo ./Linux/tuxtimings
```

## License

This project is licensed under the **GNU General Public License v3.0**. See [LICENSE](LICENSE) for the full text.

The DDR5 SPD decoding (`Linux/src/spd_decode.c`) ports algorithms from third-party reference implementations; their copyright notices and license texts are retained — see [Linux/PROVENANCE.md](Linux/PROVENANCE.md) and [Linux/licenses/](Linux/licenses/).

## References and projects used

- **[Death4two/TuxTimings](https://github.com/Death4two/TuxTimings)** — original Linux application and upstream project.
- **[ryzen_smu](https://github.com/amkillam/ryzen_smu/)** — Kernel module for reading AMD SMN and PM table; build and load separately at runtime.
- **[ZenStates-Core](https://github.com/irusanov/ZenStates-Core)** — PM table offsets and timing formulas (reimplemented in our Linux backend; used with permission).
- **[ZenTimings](https://github.com/nickspacewalker/ZenTimings)** — Windows version; TuxTimings is based on this concept.
- **[GTK4](https://gtk.org/)** — Native Linux UI toolkit.
- **[Linux kernel](https://github.com/torvalds/linux)** — SMN/sysfs interface and platform support.
- **[AMD's public documentation](https://www.amd.com/en/support/tech-docs)** — SMN/PM table and DRAM timing references.
- **Tux icon** — Tux the penguin originally by Larry Ewing, created with GIMP (`lewing@isc.tamu.edu`), used and/or modified under the terms of the original image permission.

Huge credit goes to ZenTimings and irusanov without his project this wouldn't be possible.

## Disclaimer

The original project was developed with the assistance of [Claude](https://claude.ai/) (Anthropic). This fork also uses AI-assisted development, including [ChatGPT](https://chatgpt.com/). Hardware support is under active development; use at your own risk.

## Build identity

The root `VERSION` file defines the application version. `sh scripts/version.sh app` displays the version and Git revision (plus `.dirty` for tracked changes); source archives without Git metadata use the base version. The footer and debug dumps, including PM Profiler reports, include this identity. `sh scripts/version.sh deb` and `sh scripts/version.sh arch` produce package-manager-compatible versions. The bundled PKGBUILD builds the current checkout rather than downloading upstream sources; run `makepkg -si` from this repository's root.
