//
// Created by plamen on 11/20/26.
//

#ifndef HOMELABCLIENT_AGENTCONFIG_H
#define HOMELABCLIENT_AGENTCONFIG_H

#include<string>
#include <vector>

struct AgentConfig {
    std::string brokerHost = "localhost";
    int brokerPort = 1883;
    int sendIntervalSeconds = 30;
    std::string deviceId;
    std::vector<std::string> drivesPaths;
};

AgentConfig loadConfig(const std::string& configFile);

#endif //HOMELABCLIENT_AGENTCONFIG_H
