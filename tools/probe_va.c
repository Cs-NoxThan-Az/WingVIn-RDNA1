#define WIN32_LEAN_AND_MEAN
#include <windows.h>
typedef LONG NTSTATUS;
#define NT_SUCCESS(s) ((NTSTATUS)(s) >= 0)
#include <d3dkmthk.h>
#include <stdio.h>
#include <stdint.h>

typedef NTSTATUS (WINAPI *PFN_EnumAdapters2)(D3DKMT_ENUMADAPTERS2*);
typedef NTSTATUS (WINAPI *PFN_QueryAdapterInfo)(const D3DKMT_QUERYADAPTERINFO*);
typedef NTSTATUS (WINAPI *PFN_CreateDevice)(D3DKMT_CREATEDEVICE*);
typedef NTSTATUS (WINAPI *PFN_DestroyDevice)(const D3DKMT_DESTROYDEVICE*);
typedef NTSTATUS (WINAPI *PFN_CreatePagingQueue)(D3DKMT_CREATEPAGINGQUEUE*);
typedef NTSTATUS (WINAPI *PFN_DestroyPagingQueue)(D3DDDI_DESTROYPAGINGQUEUE*);
typedef NTSTATUS (WINAPI *PFN_ReserveGpuVA)(D3DDDI_RESERVEGPUVIRTUALADDRESS*);
typedef NTSTATUS (WINAPI *PFN_FreeGpuVA)(const D3DKMT_FREEGPUVIRTUALADDRESS*);

int main(void) {
    HMODULE gdi = LoadLibraryA("gdi32.dll");
    PFN_EnumAdapters2 pEnum = (PFN_EnumAdapters2)GetProcAddress(gdi, "D3DKMTEnumAdapters2");
    PFN_QueryAdapterInfo pQuery = (PFN_QueryAdapterInfo)GetProcAddress(gdi, "D3DKMTQueryAdapterInfo");
    PFN_CreateDevice pCreateDev = (PFN_CreateDevice)GetProcAddress(gdi, "D3DKMTCreateDevice");
    PFN_DestroyDevice pDestroyDev = (PFN_DestroyDevice)GetProcAddress(gdi, "D3DKMTDestroyDevice");
    PFN_CreatePagingQueue pCreatePQ = (PFN_CreatePagingQueue)GetProcAddress(gdi, "D3DKMTCreatePagingQueue");
    PFN_DestroyPagingQueue pDestroyPQ = (PFN_DestroyPagingQueue)GetProcAddress(gdi, "D3DKMTDestroyPagingQueue");
    PFN_ReserveGpuVA pReserve = (PFN_ReserveGpuVA)GetProcAddress(gdi, "D3DKMTReserveGpuVirtualAddress");
    PFN_FreeGpuVA pFree = (PFN_FreeGpuVA)GetProcAddress(gdi, "D3DKMTFreeGpuVirtualAddress");

    D3DKMT_ENUMADAPTERS2 ea = {0};
    NTSTATUS st = pEnum(&ea);
    printf("EnumAdapters2 count=%u st=0x%X\n", ea.NumAdapters, (unsigned)st);
    D3DKMT_ADAPTERINFO infos[8] = {0};
    ea.pAdapters = infos;
    st = pEnum(&ea);
    for (UINT i = 0; i < ea.NumAdapters && i < 8; i++) {
        D3DKMT_HANDLE hAdapter = infos[i].hAdapter;
        D3DKMT_ADAPTERREGISTRYINFO reg = {0};
        D3DKMT_QUERYADAPTERINFO q = {
            .hAdapter = hAdapter,
            .Type = KMTQAITYPE_ADAPTERREGISTRYINFO,
            .pPrivateDriverData = &reg,
            .PrivateDriverDataSize = sizeof(reg)
        };
        pQuery(&q);
        wprintf(L"\nAdapter %u: %s (h=0x%X)\n", i, reg.AdapterString, hAdapter);

        // Create device & paging queue
        D3DKMT_CREATEDEVICE cd = { .hAdapter = hAdapter };
        st = pCreateDev(&cd);
        printf("  CreateDevice st=0x%X hDevice=0x%X\n", (unsigned)st, cd.hDevice);
        if (!NT_SUCCESS(st)) continue;

        D3DKMT_CREATEPAGINGQUEUE cpq = { .hDevice = cd.hDevice, .Priority = D3DDDI_PAGINGQUEUE_PRIORITY_NORMAL };
        st = pCreatePQ(&cpq);
        printf("  CreatePagingQueue st=0x%X hPQ=0x%X\n", (unsigned)st, cpq.hPagingQueue);
        if (!NT_SUCCESS(st)) {
            D3DKMT_DESTROYDEVICE dd = { .hDevice = cd.hDevice };
            pDestroyDev(&dd);
            continue;
        }

        // Test various GPU VA reservations
        uint64_t tests[][2] = {
            { 0x0, 0x0 }, // kernel choice
            { 0x0000000000100000ULL, 0x0000000000010000ULL }, // 1 MiB
            { 0x0000000080000000ULL, 0x0000000000010000ULL }, // 2 GiB
            { 0x0000002000000000ULL, 0x0000000000010000ULL }, // 128 GiB (bit 37)
            { 0x0000008000000000ULL, 0x0000000000010000ULL }, // 512 GiB (bit 39)
            { 0x0000010000000000ULL, 0x0000000000010000ULL }, // 1 TiB (bit 40)
            { 0x0000080000000000ULL, 0x0000000000010000ULL }, // 8 TiB (bit 43)
            { 0x0000100000000000ULL, 0x0000000000010000ULL }, // 16 TiB (bit 44)
            { 0x0000200000000000ULL, 0x0000000000010000ULL }, // 32 TiB (bit 45)
            { 0x0000200100000000ULL, 0x0000000000010000ULL }, // RADV_WDDM2_HEAP_START
            { 0x0000280000000000ULL, 0x0000000000010000ULL }, // RADV_WDDM2_REPLAY_HEAP_START
            { 0x0000400000000000ULL, 0x0000000000010000ULL }, // 64 TiB (bit 46)
            { 0x0000800000000000ULL, 0x0000000000010000ULL }, // 128 TiB (bit 47)
        };
        for (size_t t = 0; t < sizeof(tests)/sizeof(tests[0]); t++) {
            D3DDDI_RESERVEGPUVIRTUALADDRESS r = {
                .hPagingQueue = cpq.hPagingQueue,
                .BaseAddress = tests[t][0],
                .Size = tests[t][1] ? tests[t][1] : 0x10000ULL,
                .ReservationType = D3DDDIGPUVIRTUALADDRESS_RESERVE_NO_ACCESS,
            };
            st = pReserve(&r);
            printf("  Reserve base=0x%012llX -> st=0x%08X va=0x%012llX\n",
                   (unsigned long long)tests[t][0], (unsigned)st, (unsigned long long)r.VirtualAddress);
            if (NT_SUCCESS(st)) {
                D3DKMT_FREEGPUVIRTUALADDRESS f = {
                    .hAdapter = hAdapter,
                    .BaseAddress = r.VirtualAddress,
                    .Size = 0x10000ULL,
                };
                pFree(&f);
            }
        }

        // Also test range min=0x200100000000 max=0x280000000000 with hAdapter
        {
            D3DDDI_RESERVEGPUVIRTUALADDRESS r = {
                .hAdapter = hAdapter,
                .MinimumAddress = 0x0000200100000000ULL,
                .MaximumAddress = 0x0000280000000000ULL,
                .Size = 0x10000ULL,
                .ReservationType = D3DDDIGPUVIRTUALADDRESS_RESERVE_NO_ACCESS,
            };
            st = pReserve(&r);
            printf("  Reserve range [0x200100000000, 0x280000000000] (hAdapter) -> st=0x%08X va=0x%012llX\n",
                   (unsigned)st, (unsigned long long)r.VirtualAddress);
            if (NT_SUCCESS(st)) {
                D3DKMT_FREEGPUVIRTUALADDRESS f = { .hAdapter = hAdapter, .BaseAddress = r.VirtualAddress, .Size = 0x10000ULL };
                pFree(&f);
            }
        }
        // Also test range min=0x200100000000 max=0x280000000000 with hPagingQueue
        {
            D3DDDI_RESERVEGPUVIRTUALADDRESS r = {
                .hPagingQueue = cpq.hPagingQueue,
                .MinimumAddress = 0x0000200100000000ULL,
                .MaximumAddress = 0x0000280000000000ULL,
                .Size = 0x10000ULL,
                .ReservationType = D3DDDIGPUVIRTUALADDRESS_RESERVE_NO_ACCESS,
            };
            st = pReserve(&r);
            printf("  Reserve range [0x200100000000, 0x280000000000] (hPQ) -> st=0x%08X va=0x%012llX\n",
                   (unsigned)st, (unsigned long long)r.VirtualAddress);
            if (NT_SUCCESS(st)) {
                D3DKMT_FREEGPUVIRTUALADDRESS f = { .hAdapter = hAdapter, .BaseAddress = r.VirtualAddress, .Size = 0x10000ULL };
                pFree(&f);
            }
        }

        // Also query KMTQAITYPE_SEGMENTSIZEINFO / DriverCaps
        D3DKMT_WDDM_2_7_CAPS w27 = {0};
        D3DKMT_QUERYADAPTERINFO q2 = {
            .hAdapter = hAdapter,
            .Type = KMTQAITYPE_WDDM_2_7_CAPS,
            .pPrivateDriverData = &w27,
            .PrivateDriverDataSize = sizeof(w27),
        };
        if (NT_SUCCESS(pQuery(&q2))) {
            printf("  WDDM 2.7 Caps: HwSchSupported=%u HwSchEnabled=%u HwSchEnabledByDefault=%u\n",
                   w27.HwSchSupported, w27.HwSchEnabled, w27.HwSchEnabledByDefault);
        }

        D3DDDI_DESTROYPAGINGQUEUE dpq = { .hPagingQueue = cpq.hPagingQueue };
        pDestroyPQ(&dpq);
        D3DKMT_DESTROYDEVICE dd = { .hDevice = cd.hDevice };
        pDestroyDev(&dd);
    }
    return 0;
}
