#include <atomic>
#include <chrono>
#include <thread>
#include <csignal>
#include <iostream>
#include <string>

#include "telemetry.h"
#include "mqttConnection.h"
#include "agentConfig.h"
#include "telemetryPayload.h"

std::atomic<bool> running {true};
void onSignal(int) {
    running = false;
}

int main (int argc, char* argv[]) {
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    std::string configPath = (argc > 1) ? argv[1] : "agent.json";

    std::cout << "Initializing connection to server" << std::endl;

    try {
        AgentConfig cfg = loadConfig(configPath);
        std::string serverURI = "mqtt://" + cfg.brokerHost + ":" + std::to_string(cfg.brokerPort);

        std::vector<std::string> drivesPaths = cfg.drivesPaths;

        if (drivesPaths.empty()) {
            auto automaticPathSearch = listDiskMounts();
            if (automaticPathSearch && !automaticPathSearch->empty()) {
                drivesPaths = automaticPathSearch.value();
            }
            else
                std::cerr << "No drivesPaths found" << std::endl;
        }

        for (auto drivePath : drivesPaths) {
            std::cout << drivePath << std::endl;
        }

        mqttConnection MqttConnection(serverURI, cfg.deviceId);
        MqttConnection.connect();

        std::cout << "Running. Press Ctrl+C to stop." << std::endl;

        telemetryPayload payload;
        std::string telemetryTopic = "homelab/" + cfg.deviceId + "/telemetry";

        auto interval = std::chrono::seconds(cfg.sendIntervalSeconds);
        auto lastSend = std::chrono::steady_clock::now();

        while (running) {
            auto now = std::chrono::steady_clock::now();
            if (now - lastSend >= interval) {
                nlohmann::json payloadJSON = payload.buildTelemetryPayload(drivesPaths);
                std::string payloadStr = payloadJSON.dump();

                if (!MqttConnection.publish(telemetryTopic, payloadStr, 0, false))
                    std::cerr << "telemetry publish failed" << std::endl;
                lastSend = now;
            }
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }


        if (!MqttConnection.publish(MqttConnection.topic(), LTW_PAYLOAD, 1,  true)) {
            std::cerr << "offline not confirmed" << std::endl;
        }

        // Disconnect
        std::cout << "\nDisconnecting..." << std::endl;
        MqttConnection.disconnect();
        std::cout << "  ...OK" << std::endl;
    }
    catch (const std::exception& exc) {
        std::cerr << "Error: " << exc.what() << std::endl;
        return 1;
    }

    return 0;
}