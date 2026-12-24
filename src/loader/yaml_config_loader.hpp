#pragma once

#include "proxy_config.hpp"

#include <string>

class YamlConfigLoader {
public:
    explicit YamlConfigLoader(std::string configFilePath);

    [[nodiscard]] ProxyConfig loadConfig() const;

private:
    std::string configFilePath_;
};
