#include "mqttConnection.h"

mqttConnection::mqttConnection(const std::string& serverUri, const std::string& clientId)
    : mqttClient{serverUri, clientId},
      statusTopic{"homelab/" + clientId + "/status"} {
    mqttClient.set_callback(cb);
    mqttClient.set_connected_handler([this](const std::string&) {
        std::cout << "Connected, publishing online" << std::endl;
        mqttClient.publish(statusTopic, ONLINE_PAYLOAD, QOS, true);
    });
    connOpts = mqtt::connect_options_builder()
        .connect_timeout(TIMEOUT)
        .clean_session()
        .keep_alive_interval(std::chrono::seconds(10))
        .automatic_reconnect(std::chrono::seconds(1), std::chrono::seconds(30))
        .will(mqtt::message(statusTopic, LTW_PAYLOAD, QOS, true))
        .finalize();
}

void mqttConnection::connect() {
    mqtt::token_ptr conntok = mqttClient.connect(connOpts);
    conntok->wait();

    std::cout << "Connected" << std::endl;
}

void mqttConnection::disconnect() {
    mqttClient.disconnect()->wait();
}

bool mqttConnection::publish(const std::string& topic, const std::string &payload, int qos, bool retain) {
    mqtt::delivery_token_ptr pubtok = mqttClient.publish(topic, payload, qos, retain);

    return pubtok->wait_for(TIMEOUT);
}
