#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>

typedef void* VkInstance;
typedef void* VkPhysicalDevice;
typedef void* VkDevice;
typedef int VkResult;
typedef uint32_t VkFlags;
typedef void (*PFN_vkVoidFunction)(void);

typedef PFN_vkVoidFunction (WINAPI *PFN_vk_icdGetInstanceProcAddr)(VkInstance, const char*);
typedef VkResult (WINAPI *PFN_vkCreateInstance)(const void*, const void*, VkInstance*);
typedef VkResult (WINAPI *PFN_vkEnumeratePhysicalDevices)(VkInstance, uint32_t*, VkPhysicalDevice*);
typedef void (WINAPI *PFN_vkGetPhysicalDeviceProperties)(VkPhysicalDevice, void*);
typedef void (WINAPI *PFN_vkGetPhysicalDeviceQueueFamilyProperties)(VkPhysicalDevice, uint32_t*, void*);
typedef VkResult (WINAPI *PFN_vkCreateDevice)(VkPhysicalDevice, const void*, const void*, VkDevice*);
typedef void (WINAPI *PFN_vkDestroyDevice)(VkDevice, const void*);
typedef void (WINAPI *PFN_vkDestroyInstance)(VkInstance, const void*);

typedef struct {
    int sType; const void* pNext; VkFlags flags;
    const char* pApplicationName; uint32_t applicationVersion;
    const char* pEngineName; uint32_t engineVersion;
    uint32_t apiVersion;
} VkApplicationInfo;

typedef struct {
    int sType; const void* pNext; VkFlags flags;
    const VkApplicationInfo* pApplicationInfo;
    uint32_t enabledLayerCount; const char* const* ppEnabledLayerNames;
    uint32_t enabledExtensionCount; const char* const* ppEnabledExtensionNames;
} VkInstanceCreateInfo;

typedef struct {
    int sType; const void* pNext; VkFlags flags;
    uint32_t queueFamilyIndex; uint32_t queueCount;
    const float* pQueuePriorities;
} VkDeviceQueueCreateInfo;

typedef struct {
    int sType; const void* pNext; VkFlags flags;
    uint32_t queueCreateInfoCount; const VkDeviceQueueCreateInfo* pQueueCreateInfos;
    uint32_t enabledLayerCount; const char* const* ppEnabledLayerNames;
    uint32_t enabledExtensionCount; const char* const* ppEnabledExtensionNames;
    const void* pEnabledFeatures;
} VkDeviceCreateInfo;

typedef struct {
    uint32_t apiVersion, driverVersion, vendorID, deviceID, deviceType;
    char deviceName[256];
    uint8_t pipelineCacheUUID[16];
    uint8_t rest[1024];
} VkPhysicalDeviceProperties;

int main(int argc, char** argv) {
    const char* dll_path = argc > 1 ? argv[1] : "C:\\Games\\Grand Theft Auto VI\\rdna1-port\\mesa\\build\\src\\amd\\vulkan\\vulkan_radeon.dll";
    printf("Loading: %s\n", dll_path);
    HMODULE h = LoadLibraryExA(dll_path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!h) { printf("LoadLibrary failed: %lu\n", GetLastError()); return 1; }
    PFN_vk_icdGetInstanceProcAddr gipa = (PFN_vk_icdGetInstanceProcAddr)GetProcAddress(h, "vk_icdGetInstanceProcAddr");
    if (!gipa) { printf("No vk_icdGetInstanceProcAddr\n"); return 1; }
    PFN_vkCreateInstance pCreateInst = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    VkApplicationInfo app = { .sType = 0, .pApplicationName = "probe", .apiVersion = (1 << 22) | (3 << 12) };
    VkInstanceCreateInfo ici = { .sType = 1, .pApplicationInfo = &app };
    VkInstance inst = NULL;
    VkResult r = pCreateInst(&ici, NULL, &inst);
    printf("vkCreateInstance = %d\n", r);
    if (r != 0) return 2;

    PFN_vkEnumeratePhysicalDevices pEnum = (PFN_vkEnumeratePhysicalDevices)gipa(inst, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties pProps = (PFN_vkGetPhysicalDeviceProperties)gipa(inst, "vkGetPhysicalDeviceProperties");
    PFN_vkGetPhysicalDeviceQueueFamilyProperties pQFP = (PFN_vkGetPhysicalDeviceQueueFamilyProperties)gipa(inst, "vkGetPhysicalDeviceQueueFamilyProperties");
    PFN_vkCreateDevice pCreateDev = (PFN_vkCreateDevice)gipa(inst, "vkCreateDevice");
    PFN_vkDestroyDevice pDestroyDev = (PFN_vkDestroyDevice)gipa(inst, "vkDestroyDevice");
    PFN_vkDestroyInstance pDestroyInst = (PFN_vkDestroyInstance)gipa(inst, "vkDestroyInstance");

    uint32_t count = 0;
    pEnum(inst, &count, NULL);
    printf("Physical devices: %u\n", count);
    if (count == 0) { pDestroyInst(inst, NULL); return 3; }
    VkPhysicalDevice devs[8] = {0};
    pEnum(inst, &count, devs);
    for (uint32_t i = 0; i < count && i < 8; i++) {
        VkPhysicalDeviceProperties props = {0};
        pProps(devs[i], &props);
        printf("[%u] %04x:%04x %s (driver=0x%x api=0x%x)\n", i, props.vendorID, props.deviceID, props.deviceName, props.driverVersion, props.apiVersion);
        uint32_t qcount = 0;
        pQFP(devs[i], &qcount, NULL);
        uint32_t qbuf[64 * 6] = {0};
        pQFP(devs[i], &qcount, qbuf);
        float prio = 1.0f;
        VkDeviceQueueCreateInfo qcis[4] = {0};
        uint32_t nq = 0;
        for (uint32_t q = 0; q < qcount && nq < 4; q++) {
            qcis[nq].sType = 2;
            qcis[nq].queueFamilyIndex = q;
            qcis[nq].queueCount = 1;
            qcis[nq].pQueuePriorities = &prio;
            nq++;
        }
        VkDeviceCreateInfo dci = { .sType = 3, .queueCreateInfoCount = nq, .pQueueCreateInfos = qcis };
        VkDevice dev = NULL;
        r = pCreateDev(devs[i], &dci, NULL, &dev);
        printf("  vkCreateDevice(all %u queue families) = %d\n", nq, r);
        if (r == 0) {
            pDestroyDev(dev, NULL);
            printf("  SUCCESS: Device created and destroyed cleanly!\n");
        }
    }
    pDestroyInst(inst, NULL);
    return r;
}
