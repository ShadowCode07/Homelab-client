//
// Created by plamen on 12/11/26.
//

#include <format>
#include <chrono>
#include "telemetryPayload.h"

telemetryPayload::telemetryPayload()
    :   lastCpu_{readCpuTimes()}
{

}

nlohmann::json telemetryPayload::buildTelemetryPayload(const std::vector<std::string>& drivePaths) {
    nlohmann::json j;

    std::optional<CpuTimes> currentCpuTimes = readCpuTimes();
    std::optional<double> cpuPercentDiff;

    if (lastCpu_ && currentCpuTimes)
        cpuPercentDiff = cpuPercent(*lastCpu_, *currentCpuTimes);

    if (cpuPercentDiff)
        j["cpuPercent"] = *cpuPercentDiff;
    else
        j["cpuPercent"] = nullptr;

    if (currentCpuTimes)
        lastCpu_ = currentCpuTimes;


    std::optional<std::uint64_t> uptime = readUptimeSeconds();
    if (uptime)
        j["uptime"] = *uptime;
    else
        j["uptime"] = nullptr;


    std::optional<MemInfo> currentMemInfo = readMemInfo();
    if (currentMemInfo) {
        j["memory"]["totalBytes"] = currentMemInfo->totalBytes;
        j["memory"]["availableBytes"] = currentMemInfo->availableBytes;
    }
    else
        j["memory"] = nullptr;

    j["disks"] = nlohmann::json::array();

    for (const auto& drivePath : drivePaths) {
        std::optional<DiskInfo> diskInfo =  readDiskInfo(drivePath);
        if (!diskInfo)
            continue;

        nlohmann::json disk;
        disk["path"] = drivePath;
        disk["totalBytes"] = diskInfo->totalBytes;
        disk["availableBytes"] = diskInfo->availableBytes;
        j["disks"].push_back(disk);
    }

    auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    j["timestamp"] = std::format("{:%FT%TZ}", now);

    return j;
}