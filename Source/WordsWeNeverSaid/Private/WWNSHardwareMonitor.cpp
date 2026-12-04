#include "WWNSHardwareMonitor.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "RHIGlobals.h"
#include "WWNSLog.h"

#if PLATFORM_LINUX
#include <stdio.h>
#endif

namespace
{
    constexpr uint32 VendorNvidia = 0x10DE;
    constexpr uint32 VendorAmd = 0x1002;

    // Minimal NVML types (nvml.h). Everything is plain C, so these layouts are stable.
    using nvmlReturn_t = int32;
    using nvmlDevice_t = void*;
    struct nvmlUtilization_t { uint32 gpu; uint32 memory; };
    struct nvmlMemory_t { uint64 total; uint64 free; uint64 used; };
    struct nvmlPciInfo_t
    {
        char busIdLegacy[16];
        uint32 domain;
        uint32 bus;
        uint32 device;
        uint32 pciDeviceId; // (device id << 16) | vendor id
        uint32 pciSubSystemId;
        char busId[32];
    };
    constexpr nvmlReturn_t NVML_SUCCESS = 0;
    constexpr int32 NVML_TEMPERATURE_GPU = 0;
    constexpr int32 NVML_CLOCK_GRAPHICS = 0;

#if PLATFORM_LINUX
    /** Reads a small sysfs file. FFileHelper trusts the reported size (4096 for sysfs), so use stdio. */
    bool ReadSysfs(const FString& Path, FString& Out)
    {
        FILE* File = fopen(TCHAR_TO_UTF8(*Path), "r");
        if (!File)
        {
            return false;
        }
        char Buffer[256];
        const size_t Read = fread(Buffer, 1, sizeof(Buffer) - 1, File);
        fclose(File);
        Buffer[Read] = 0;
        Out = FString(UTF8_TO_TCHAR(Buffer)).TrimStartAndEnd();
        return Read > 0;
    }

    bool ReadSysfsInt(const FString& Path, int64& Out)
    {
        FString Text;
        if (!ReadSysfs(Path, Text))
        {
            return false;
        }
        Out = FCString::Strtoi64(*Text, nullptr, 0); // handles "0x73bf" too
        return true;
    }
#endif
}

struct FWWNSHardwareMonitor::FNvml
{
    nvmlReturn_t (*Init)() = nullptr;
    nvmlReturn_t (*Shutdown)() = nullptr;
    nvmlReturn_t (*GetCount)(uint32*) = nullptr;
    nvmlReturn_t (*GetHandleByIndex)(uint32, nvmlDevice_t*) = nullptr;
    nvmlReturn_t (*GetPciInfo)(nvmlDevice_t, nvmlPciInfo_t*) = nullptr;
    nvmlReturn_t (*GetUtilization)(nvmlDevice_t, nvmlUtilization_t*) = nullptr;
    nvmlReturn_t (*GetMemoryInfo)(nvmlDevice_t, nvmlMemory_t*) = nullptr;
    nvmlReturn_t (*GetTemperature)(nvmlDevice_t, int32, uint32*) = nullptr;
    nvmlReturn_t (*GetClockInfo)(nvmlDevice_t, int32, uint32*) = nullptr;
    nvmlReturn_t (*GetPowerUsage)(nvmlDevice_t, uint32*) = nullptr;
};

FWWNSHardwareMonitor::FWWNSHardwareMonitor()
{
    if (GRHIVendorId == VendorNvidia && InitNvml())
    {
        Source = TEXT("NVML");
    }
#if PLATFORM_LINUX
    else if (GRHIVendorId == VendorAmd && InitAmdgpu())
    {
        Source = TEXT("amdgpu");
    }
#endif
    UE_LOG(LogWWNSPerf, Log, TEXT("Hardware monitor: GPU %s (vendor 0x%04X device 0x%04X), source %s"),
        *GRHIAdapterName, GRHIVendorId, GRHIDeviceId, Source.IsEmpty() ? TEXT("none (GPU time only)") : *Source);
}

FWWNSHardwareMonitor::~FWWNSHardwareMonitor()
{
    ShutdownNvml();
}

void FWWNSHardwareMonitor::Sample()
{
    if (Nvml)
    {
        SampleNvml();
    }
#if PLATFORM_LINUX
    else if (!AmdDevicePath.IsEmpty())
    {
        SampleAmdgpu();
    }
#endif
}

bool FWWNSHardwareMonitor::InitNvml()
{
#if PLATFORM_WINDOWS
    NvmlDll = FPlatformProcess::GetDllHandle(TEXT("nvml.dll"));
#elif PLATFORM_LINUX
    NvmlDll = FPlatformProcess::GetDllHandle(TEXT("libnvidia-ml.so.1"));
#endif
    if (!NvmlDll)
    {
        return false;
    }

    Nvml = MakeUnique<FNvml>();
    auto Resolve = [this](auto& Fn, const TCHAR* Name)
    {
        Fn = reinterpret_cast<std::remove_reference_t<decltype(Fn)>>(FPlatformProcess::GetDllExport(NvmlDll, Name));
        return Fn != nullptr;
    };
    const bool bResolved =
        Resolve(Nvml->Init, TEXT("nvmlInit_v2")) &&
        Resolve(Nvml->Shutdown, TEXT("nvmlShutdown")) &&
        Resolve(Nvml->GetCount, TEXT("nvmlDeviceGetCount_v2")) &&
        Resolve(Nvml->GetHandleByIndex, TEXT("nvmlDeviceGetHandleByIndex_v2")) &&
        Resolve(Nvml->GetUtilization, TEXT("nvmlDeviceGetUtilizationRates")) &&
        Resolve(Nvml->GetMemoryInfo, TEXT("nvmlDeviceGetMemoryInfo"));
    // Optional extras.
    Resolve(Nvml->GetPciInfo, TEXT("nvmlDeviceGetPciInfo_v3"));
    Resolve(Nvml->GetTemperature, TEXT("nvmlDeviceGetTemperature"));
    Resolve(Nvml->GetClockInfo, TEXT("nvmlDeviceGetClockInfo"));
    Resolve(Nvml->GetPowerUsage, TEXT("nvmlDeviceGetPowerUsage"));

    if (!bResolved || Nvml->Init() != NVML_SUCCESS)
    {
        Nvml.Reset();
        FPlatformProcess::FreeDllHandle(NvmlDll);
        NvmlDll = nullptr;
        return false;
    }

    // Pick the NVIDIA GPU the game renders on (laptops can have more than one GPU).
    uint32 Count = 0;
    Nvml->GetCount(&Count);
    for (uint32 i = 0; i < Count; ++i)
    {
        nvmlDevice_t Device = nullptr;
        if (Nvml->GetHandleByIndex(i, &Device) != NVML_SUCCESS)
        {
            continue;
        }
        nvmlPciInfo_t Pci = {};
        const bool bMatches = Nvml->GetPciInfo && Nvml->GetPciInfo(Device, &Pci) == NVML_SUCCESS
            && (Pci.pciDeviceId >> 16) == GRHIDeviceId;
        if (bMatches || !NvmlDevice)
        {
            NvmlDevice = Device;
        }
        if (bMatches)
        {
            break;
        }
    }
    if (!NvmlDevice)
    {
        ShutdownNvml();
        return false;
    }
    return true;
}

void FWWNSHardwareMonitor::SampleNvml()
{
    nvmlUtilization_t Utilization = {};
    if (Nvml->GetUtilization(NvmlDevice, &Utilization) == NVML_SUCCESS)
    {
        GpuUtilization = static_cast<float>(Utilization.gpu);
    }
    nvmlMemory_t Memory = {};
    if (Nvml->GetMemoryInfo(NvmlDevice, &Memory) == NVML_SUCCESS)
    {
        VramUsed = static_cast<int64>(Memory.used);
        VramTotal = static_cast<int64>(Memory.total);
    }
    uint32 Value = 0;
    if (Nvml->GetTemperature && Nvml->GetTemperature(NvmlDevice, NVML_TEMPERATURE_GPU, &Value) == NVML_SUCCESS)
    {
        GpuTemperature = static_cast<float>(Value);
    }
    if (Nvml->GetClockInfo && Nvml->GetClockInfo(NvmlDevice, NVML_CLOCK_GRAPHICS, &Value) == NVML_SUCCESS)
    {
        GpuClockMHz = static_cast<int32>(Value);
    }
    if (Nvml->GetPowerUsage && Nvml->GetPowerUsage(NvmlDevice, &Value) == NVML_SUCCESS)
    {
        GpuPowerWatts = Value / 1000.0f; // milliwatts
    }
}

void FWWNSHardwareMonitor::ShutdownNvml()
{
    if (Nvml && Nvml->Shutdown)
    {
        Nvml->Shutdown();
    }
    Nvml.Reset();
    NvmlDevice = nullptr;
    if (NvmlDll)
    {
        FPlatformProcess::FreeDllHandle(NvmlDll);
        NvmlDll = nullptr;
    }
}

#if PLATFORM_LINUX
bool FWWNSHardwareMonitor::InitAmdgpu()
{
    TArray<FString> Cards;
    IFileManager::Get().FindFiles(Cards, TEXT("/sys/class/drm/card*"), false, true);
    for (const FString& Card : Cards)
    {
        if (Card.Contains(TEXT("-"))) // connectors such as card1-eDP-1
        {
            continue;
        }
        const FString Device = FString::Printf(TEXT("/sys/class/drm/%s/device"), *Card);
        int64 Vendor = 0, Id = 0;
        if (ReadSysfsInt(Device / TEXT("vendor"), Vendor) && ReadSysfsInt(Device / TEXT("device"), Id)
            && Vendor == VendorAmd && Id == GRHIDeviceId)
        {
            AmdDevicePath = Device;
            TArray<FString> Hwmons;
            IFileManager::Get().FindFiles(Hwmons, *(Device / TEXT("hwmon/hwmon*")), false, true);
            if (Hwmons.Num() > 0)
            {
                AmdHwmonPath = Device / TEXT("hwmon") / Hwmons[0];
            }
            return true;
        }
    }
    return false;
}

void FWWNSHardwareMonitor::SampleAmdgpu()
{
    int64 Value = 0;
    if (ReadSysfsInt(AmdDevicePath / TEXT("gpu_busy_percent"), Value))
    {
        GpuUtilization = static_cast<float>(Value);
    }
    if (ReadSysfsInt(AmdDevicePath / TEXT("mem_info_vram_used"), Value))
    {
        VramUsed = Value;
    }
    if (ReadSysfsInt(AmdDevicePath / TEXT("mem_info_vram_total"), Value))
    {
        VramTotal = Value;
    }
    if (!AmdHwmonPath.IsEmpty())
    {
        if (ReadSysfsInt(AmdHwmonPath / TEXT("temp1_input"), Value))
        {
            GpuTemperature = Value / 1000.0f; // millidegrees
        }
        if (ReadSysfsInt(AmdHwmonPath / TEXT("freq1_input"), Value))
        {
            GpuClockMHz = static_cast<int32>(Value / 1000000); // Hz
        }
        if (ReadSysfsInt(AmdHwmonPath / TEXT("power1_average"), Value) || ReadSysfsInt(AmdHwmonPath / TEXT("power1_input"), Value))
        {
            GpuPowerWatts = Value / 1000000.0f; // microwatts
        }
    }
}
#endif
