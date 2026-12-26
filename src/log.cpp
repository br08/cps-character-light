// cps::log do plugin. Substitui o plugin_log.cpp do SDK, que depende de recursos só do compilador da Microsoft.
#include "cps_log.hpp"

namespace cps::log {
namespace {
const cps_api* log_api = nullptr;
cps_client log_client = 0;
} // namespace

void bind(const cps_api* api, cps_client self) {
    log_api = api;
    log_client = self;
}

void write(std::string_view level, std::string_view message) {
    int index = level == "warn"    ? CPS_LOG_WARNING
                : level == "error" ? CPS_LOG_ERROR
                : level == "debug" ? CPS_LOG_DEBUG
                                   : CPS_LOG_INFO;
    if (log_api)
        log_api->log(log_client, index, std::string(message).c_str());
}
} // namespace cps::log
