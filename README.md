# WingVIn-RDNA1

Minimal patches, probes, build scripts, and benchmarks to run **WingVIn** (`radv/wddm2`) on **AMD RDNA 1 GPUs** (verified on **RX 5700 XT**, `1002:0x731f:0xc1`, Navi 10 / `gfx1010`) under **Windows 11**.

> **No game files, binaries, or proprietary DLLs are included in this repository.** Bring your own WingVIn/PengVIn source and build locally.

## Why Stock WingVIn Fails on RDNA 1 (Windows)

On Windows WDDM2, stock WingVIn's `radv/wddm2` driver fails during `vkCreateDevice` with:

```text
radv/wddm2: the card's own scheduling is off
radv/wddm2: MapGpuVirtualAddress failed: 0xC0000001 for 64 KiB at 0x0 from 0x200100000000 to 0x280000000000
radv/wddm2: ReserveGpuVirtualAddress failed: 0xC0000001
radv/wddm2: creating the compute queue aux buffer failed
```

Using [`tools/probe_va.c`](tools/probe_va.c), we verified directly on real RX 5700 XT hardware that Windows WDDM2 exposes a **44-bit GPU virtual address space** (`0x0`–`0x0FFFFFFFFFFF`, 16 TiB) and reports `HwSchSupported=0`:

- `0x080000000000` (8 TiB, bit 43) → **OK**
- `0x100000000000` (16 TiB, bit 44) → **`0xC0000001` (refused)**
- `0x200100000000` (32 TiB, bit 45, WingVIn's hardcoded heap) → **`0xC0000001` (refused)**

## What This Repo Patches

### 1. Mesa `26.3.3` + WingVIn `patches/windows/mesa.patch` → [`patches/mesa-rdna1-wddm2-44bit.patch`](patches/mesa-rdna1-wddm2-44bit.patch)
- **`src/amd/vulkan/winsys/wddm2/radv_wddm2_bo.h`**: shifts the WDDM2 GPU VA heaps into 44-bit space (`0x080000000000` / `0x080100000000` / `0x090000000000` / `0x0B0000000000`) and shifts `RADV_WDDM2_PRT_WA_CONTROL_BIT` from `44` → `42`.
- **`src/amd/vulkan/nir/radv_nir_rt_common.c`**: updates `is_known` (`0x1200`) and `radv_scene_address` (`0x090000000000`) to match the 44-bit zeros region.
- **`src/amd/vulkan/nir/radv_nir_lower_abi.c`**, **`radv_shader.c`**, **`radv_shader_info.c`**: ports the three `LOAD_PROVOKING_VTX` `gfx_level >= GFX10_3` gates from [`bit-twins/PengVIn-for-RDNA1`](https://github.com/bit-twins/PengVIn-for-RDNA1).

### 2. WingVIn (`commit fbc70cfd`) → [`patches/wingvin-rdna1-windows.patch`](patches/wingvin-rdna1-windows.patch)
- **`crates/pengvin-shader/src/recode/buffers.rs`**: updates Windows `ADDRESS_BIT` from `12` (bit 44) to `10` (bit 42).
- **`apps/pengvin/src/stream_pager/{held,backing,ledger,startup}.rs`**: ports the `HostOnly` Window B RAM-twin restore fix from `bit-twins/PengVIn-for-RDNA1`.
- **`crates/pengvin-vk/src/vk/texture_heap.rs`**: adds a 5-second VRAM OOM backoff cooldown and rate-limited warnings to eliminate `VkResult(-2)` retry storms under WDDM2 budget pressure.
- **`crates/pengvin-gui/ui/app.slint`**: custom launcher branding (**`WingVIn RDNA 1 — Made by Mute (IDER)`**).

## Verified Benchmarks (`RX 5700 XT`, `ray_tracing = "off"`)

Test system: Ryzen 5 7500F (6c/12t), 32 GB DDR5-6000, ASRock B850M Riptide WiFi (ReBAR ON 8192 MB), Windows 11 26H2 (`26300.10253`), Adrenalin `26.12.1` (`32.0.21045.35002`).

| Mode | Render Res | Provider | FPS | 1% Low | Frame Time | VRAM Used | Errors |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: | :---: |
| **FSR 3.1.6 Quality + Apex NR 2× FG** (`2560x1080`, Balanced, `frame_warp = false`) | `1696x720` | FSR `3.1.6` + Apex NR V.B20 | **22.2–32.3 base (~44–64 shown)** | **17.4–24.3 base** | **30.6–44.9 ms base** | `6,565–6,740 MB` | 0 |
| **TAAU 67%** (`1920x1080`, Balanced + `frame_warp`) | `1280x720` | Built-in TAAU | **30.3** *(peak 38.0)* | **24.3** | **32.6 ms** | `6,540 / 6,791 MB` | 0 |
| **TAAU 67%** (`2560x1080`, High) | `1696x720` | Built-in TAAU | 26.6–28.2 | 22.4–25.6 | 35.6 ms | `6,825–6,936 MB` | 0 |
| **FSR 3 Quality + 2× FG** (`2560x1080`, High) | `1696x720` | FSR `3.1.6` + FG 2× | 21.0 base (~42 shown) | 16.4 base | 46.6 ms base | `6,941 MB` | 0 |
| **Native `2560x1080`** (Balanced, `rdna1_* = false`) | `2560x1080` | None | `21.3–23.3` | `20.9` | `42.9–44.1 ms` | `6,561 / 6,707 MB` | 0 |
| **Native `1920x1080` (windowed)** (High) | `1920x1080` | None | `18.4–21.9` | `15.2–17.2` | `48.9–54.4 ms` | `6,789–6,804 MB` | 0 |
| **Native `2560x1080`** (Perf, No FG, `frame_start = "off"`) | `2560x1080` | None | `17.8–20.5` | `15.5–18.3` | `48.6–56.4 ms` | `6,626 / 6,797 MB` | 0 |
| **FSR 3.1.6 Native AA + Apex NR 2× FG** (`2560x1080`, Balanced) | `2560x1080` | FSR `3.1.6` + Apex NR V.B20 | `17.4–18.5 base (~35–38 shown)` | `15.3–16.9 base` | `52.2–57.6 ms base` | `7,267 MB` | 0 |
| **Native `2560x1080`** (High) | `2560x1080` | None | `14.4–16.3` | `12.7–13.1` | `60.4–69.4 ms` | `6,804–6,826 MB` | 0 |
| **FSR 4 Native AA** (`2560x1080`, High) | `2560x1080` | FSR `3.1.6` | `12.7` | `11.4` | `77.9 ms` | `6,732 MB` | 0 |

See [`BENCHMARKS.md`](BENCHMARKS.md) for full telemetry (temps, power, clocks, RAM, and logs).

## Build Instructions

### Prerequisites
- Visual Studio 2022 Build Tools (C++ workload + Windows SDK)
- LLVM (`clang-cl`, `lld-link`)
- Rust `1.100.1` (`x86_64-pc-windows-msvc`)
- Python 3.12+ with `meson`, `mako`, `pyyaml`, `packaging`
- `ninja`, `win_flex`, `win_bison`, `glslangValidator`

### Steps
1. Clone upstream WingVIn and Mesa `mesa-26.3.3`:
   ```powershell
   git clone --depth 1 https://git.gtahub.st/wingvindev/WingVIn.git WingVIn
   git clone --depth 1 --branch mesa-26.3.3 https://gitlab.freedesktop.org/mesa/mesa.git mesa
   ```
2. Apply patches:
   ```powershell
   git -C WingVIn apply ../patches/wingvin-rdna1-windows.patch
   git -C mesa apply --whitespace=nowarn ../WingVIn/patches/windows/mesa.patch
   git -C mesa apply --whitespace=nowarn ../patches/mesa-rdna1-wddm2-44bit.patch
   ```
3. Build both:
   ```powershell
   ./scripts/build-mesa.ps1 -MesaDir .\mesa
   ./scripts/build-wingvin.ps1 -WingVInDir .\WingVIn
   ```
4. Back up your existing `WingVIn.exe` and `deps\mesa-inst\bin\vulkan_radeon.dll`, then copy the newly built binaries in place.
5. Verify with:
   ```powershell
   .\WingVIn.exe win-check
   ```

## Diagnostic Tools
- [`tools/probe_va.c`](tools/probe_va.c): tests `D3DKMTReserveGpuVirtualAddress` across GPU VA bit boundaries and queries `HwSchSupported`.
- [`tools/probe_vk.c`](tools/probe_vk.c): loads a standalone `vulkan_radeon.dll` and tests `vkCreateDevice` across all queue families.

## Credits & License
- **WingVIn** (`wingvindev/WingVIn`) — GPL-3.0-or-later
- **PengVIn** (`rad:z2K8fticzSEZb5PF9YDFk2GHY3V3b`) — GPL-3.0-or-later
- **PengVIn-for-RDNA1** ([`bit-twins/PengVIn-for-RDNA1`](https://github.com/bit-twins/PengVIn-for-RDNA1)) — GPL-3.0-or-later
- **Mesa / RADV** — MIT
- This repository is licensed under **GPL-3.0-or-later** (see [`LICENSE`](LICENSE)); Mesa patches are under **MIT**.
