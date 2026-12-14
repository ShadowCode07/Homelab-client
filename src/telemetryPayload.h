//
// Created by plamen on 12/11/26.
//

#pragma once

#include <string>
#include <vector>
#include <optional>
#include <nlohmann/json.hpp>
#include "telemetry.h"

class telemetryPayload {
    public:
        telemetryPayload();
        nlohmann::json buildTelemetryPayload(const std::vector<std::string>& drivePaths);
    private:
        std::optional<CpuTimes> lastCpu_;
};
