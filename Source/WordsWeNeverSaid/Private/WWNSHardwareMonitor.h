#pragma once

#include "CoreMinimal.h"

/**
 * Reads GPU utilization, VRAM, temperature, clock and power from the driver, for the
 * performance overlay. The engine itself only reports GPU *time* on PC.
 *
 *  - NVIDIA (Windows and Linux): NVML, loaded at runtime from the driver
 *    (nvml.dll / libnvidia-ml.so.1), so nothing is linked or shipped.
 *  - AMD on Linux: the amdgpu sysfs files.
 *  - Anything else: values stay at -1 and the overlay shows GPU time only.
 *
 * Utilization is for the whole GPU (all processes), as in Task Manager / nvidia-smi.
 */
class FWWNSHardwareMonitor
{
public:
    FWWNSHardwareMonitor();
    ~FWWNSHardwareMonitor();

    /** Refreshes the values. Cheap, but meant for a few times a second, not every frame. */
    void Sample();

    /** "NVML", "amdgpu", or empty when no driver source was found. */
    const FString& GetSource() const { return Source; }

    float GpuUtilization = -1.0f;  // percent
    int64 VramUsed = -1;           // bytes
    int64 VramTotal = -1;          // bytes
    float GpuTemperature = -1.0f;  // °C
    int32 GpuClockMHz = -1;
    float GpuPowerWatts = -1.0f;

private:
    bool InitNvml();
    void SampleNvml();
    void ShutdownNvml();

    FString Source;

    // NVML, resolved with GetDllExport. Signatures follow nvml.h.
    void* NvmlDll = nullptr;
    void* NvmlDevice = nullptr;
    struct FNvml;
    TUniquePtr<FNvml> Nvml;

#if PLATFORM_LINUX
    bool InitAmdgpu();
    void SampleAmdgpu();
    FString AmdDevicePath; // /sys/class/drm/cardN/device
    FString AmdHwmonPath;  // .../hwmon/hwmonM
#endif
};
