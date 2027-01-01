# WingVIn RDNA 1 (Windows) — Benchmarks & Technical Notes

Test system:
- **GPU:** AMD Radeon RX 5700 XT (`1002:0x731f:0xc1`, Navi 10 / `gfx1010`, 8 GB GDDR6, Resizable BAR ON 8192 MB)
- **Driver:** Adrenalin `26.12.1` (`32.0.21045.35002`) + custom patched `radv/wddm2` (`vulkan_radeon.dll`, Mesa `26.3.3`)
- **CPU / RAM:** AMD Ryzen 5 7500F (6c/12t), 32 GB DDR5-6000
- **Motherboard:** ASRock B850M Riptide WiFi (BIOS `4.43`)
- **OS:** Windows 11 26H2 (`26300.10253`), `HwSchSupported=0`

## Root Cause Fix Summary
On Windows WDDM2, RX 5700 XT exposes a **44-bit GPU VA space** (`0x0`–`0x0FFFFFFFFFFF`, 16 TiB). Upstream WingVIn's `radv/wddm2` driver hardcoded heaps at bit 45 (`0x200000000000`–`0x280000000000`), causing every `ReserveGpuVirtualAddress` / `MapGpuVirtualAddress` call to fail with `0xC0000001`.

### Patches Applied
- **Mesa (`vulkan_radeon.dll`, build ID `57001010101044b170000000000000000000d001`):**
  - `src/amd/vulkan/winsys/wddm2/radv_wddm2_bo.h`: shifted VA heaps to 44-bit range (`0x080000000000` / `0x080100000000` / `0x090000000000` / `0x0B0000000000`), `RADV_WDDM2_PRT_WA_CONTROL_BIT` `44` → `42`.
  - `src/amd/vulkan/nir/radv_nir_rt_common.c`: updated `is_known` (`0x1200`) and `radv_scene_address` (`0x090000000000`).
  - `src/amd/vulkan/nir/radv_nir_lower_abi.c`, `radv_shader.c`, `radv_shader_info.c`: ported `LOAD_PROVOKING_VTX` `gfx_level >= GFX10_3` gates from `bit-twins/PengVIn-for-RDNA1`.
- **WingVIn (`WingVIn.exe`, `commit=fbc70cfd (dirty)`):**
  - `crates/pengvin-shader/src/recode/buffers.rs`: Windows `ADDRESS_BIT` `12` → `10`.
  - `apps/pengvin/src/stream_pager/{held,backing,ledger,startup}.rs`: ported `HostOnly` Window B RAM-twin restore fix from `bit-twins/PengVIn-for-RDNA1`.

## Performance Results (`2560x1080` output, `ray_tracing = "off"`, `console = "series-s"`)

| Run | Mode | Render Res | Provider | FPS | 1% Low | Frame Time | GPU / Clock / Temp / Power | VRAM Used | RAM Free | Errors | Log |
| :---: | :--- | :--- | :--- | :---: | :---: | :---: | :--- | :---: | :---: | :---: | :--- |
| 1 | **TAAU 67%** | `1696x720` | Built-in TAAU | **26.6–28.2** | **22.4–25.6** | **35.6 ms** | 90–91%, 2007 MHz, 70–72°C, 156–161 W | 6,825–6,936 MB | 8,826 MB | 0 | `20261231-234027-15484.log` |
| 2 | **Native (`upscaler = "off"`)** | `2560x1080` | None | 14.4–16.3 | 12.7–13.1 | 60.4–69.4 ms | 93–96%, 2008 MHz, 71–73°C, 159–167 W | 6,804–6,826 MB | 7,011 MB | 0 | `20261231-235710-11488.log` |
| 3 | **FSR 4 Native AA** | `2560x1080` | FSR `3.1.6` | 12.7 | 11.4 | 77.9 ms | 95%, 2008 MHz, 70°C, 158 W | 6,732 MB | 7,405 MB | 0 | `20261231-235949-14680.log` |
| 4 | **FSR 3 Quality + 2× FG** | `1696x720` | FSR `3.1.6` + FG 2× | **21.0 base (~42 presented)** | 16.4 base | 46.6 ms base | 96%, 2008 MHz, 71°C, 160 W | 6,941 MB | 7,828 MB | 0 | `20270101-000311-3764.log` |
| 5 | **Native `1920x1080` (windowed)** | `1920x1080` | None | 18.4–21.9 | 15.2–17.2 | 48.9–54.4 ms | 95–97%, 2004–2007 MHz, 74–76°C, 166–177 W | 6,789–6,804 MB | 7,913–8,102 MB | 0 *(4,766 OOMs)* | `20270101-001125-18116.log` |
| 6 | **Step 1: Balanced `1920x1080` TAAU 67% + `frame_warp`** | `1280x720` | Built-in TAAU | **30.3** *(peak 38.0)* | **24.3** | **32.6 ms** | 87%, 2010 MHz, 68°C, 145 W | 6,540 / 6,791 MB | 9,041 MB | 0 *(0 OOMs)* | `20270101-002313-3760.log` |
| 7 | **Step 2: Balanced Native `2560x1080`, `rdna1_* = false`** | `2560x1080` | None | 21.3–23.3 | 20.9 | 42.9–44.1 ms | 91–94%, 1998 MHz, 67–71°C, 164–171 W | 6,561 / 6,707 MB | 8,070 MB | 0 *(0 OOMs)* | `20270101-020043-13904.log` |
| 8 | **Step 3: Balanced `2560x1080` FSR 3.1.6 Native AA + Apex NR 2× FG + `frame_warp`** | `2560x1080` | FSR `3.1.6` + Apex NR V.B20 | 17.4–18.5 base (~35–38 shown) | 15.3–16.9 base | 52.2–57.6 ms base | 91–97%, 2002–2004 MHz, 69–71°C, 154–159 W | 7,267 MB *(~7.17–7.4 GiB HUD)* | 7,786 MB | 0 *(0 OOMs)* | `20270101-021838-4948.log` |
| 9 | **Optimal: Balanced `2560x1080` FSR 3.1.6 Quality + Apex NR 2× FG (`frame_warp = false`)** | `1696x720` | FSR `3.1.6` + Apex NR V.B20 | **22.2–32.3 base (~44–64 shown, 46.8 avg)** | **17.4–24.3 base** | **30.6–44.9 ms base** | 89–93%, 2001–2010 MHz, 70–76°C, 145–170 W | 6,565–6,740 / 6,749 MB | 7,785 MB | 0 *(0 OOMs)* | `20270101-023249-18660.log` |
| 10 | **Low-Latency Native `2560x1080` (No FG, `frame_start = "off"`, Perf graphics)** | `2560x1080` | None | **17.8–20.5** | **15.5–18.3** | **48.6–56.4 ms** | 87–94%, 2002–2003 MHz, 68–72°C, 156–162 W | 6,626 / 6,797 MB *(950 MB textures in RAM)* | 9,073 MB | 0 *(0 OOMs)* | `20270101-025911-15476.log` |

### Notes
- First-run shader compilation (`61,011` shaders, 12/12 workers): ~12 minutes, **0 errors**, cached afterward (subsequent boots ~9 seconds).
- All tested runs had `moved out 0 MB` (no VRAM paging to system RAM) and `0% uneven` in steady gameplay.
- `pager_vram`: `bind_failed=0`, `unbind_failed=0`, `upload_failed=0`, `stale_vram=0`, `no_memory=0`, `stuck=0`.
