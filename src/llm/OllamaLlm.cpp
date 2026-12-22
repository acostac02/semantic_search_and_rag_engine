//
// Created by arisu on 19/12/2026.
//
#include "OllamaLlm.h"

#include <string>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "common/errors.h"

namespace {
    constexpr int kMaxAttempts = 5;
}

OllamaLlm::OllamaLlm(const LlmConfig &llm_config) : llm_config_(llm_config), client_(llm_config.host, llm_config.port) {
}

/**
 *
 * @param system instruction
 * @param user
 * @return
 */
std::string OllamaLlm::generate(const std::string& system, const std::string& user) {
    if (system.empty() || user.empty()) {
        throw std::invalid_argument("system and user prompts cannot be empty");
    }

    const nlohmann::json body = {
        {"model", llm_config_.model},
        {"stream", false},
        {"think", false},
        {"messages", nlohmann::json::array({
            {{"role", "system"}, {"content", system}},
            {{"role", "user"},   {"content", user}}
        })}
    };
    const std::string payload = body.dump();
    const std::string path = "/api/chat";

    std::chrono::milliseconds delay{500};

    for (int attempt = 1; ; ++attempt) {
        auto res = client_.Post(path, payload, "application/json");

        if (res && res->status == 200) {
            try {
                return nlohmann::json::parse(res->body)
                    .at("message").at("content").get<std::string>();
            } catch (const nlohmann::json::exception& e) {
                throw std::runtime_error(std::string("Invalid LLM response: ") + e.what());
            }
        }

        // Retry only on connection errors and 429/5xx.
        //Do not retry on Read (timeout), it will throw an in-course generation
        const bool transient =
            (!res && res.error() == httplib::Error::Connection) ||
            (res && (res->status == 429 || res->status >= 500));

        if (!transient || attempt >= kMaxAttempts) {
            throw std::runtime_error("LLM request failed after " + std::to_string(attempt) +
                                     " attempt(s): " + describe_error(res));
        }

        std::this_thread::sleep_for(delay);
        delay *= 2;
    }
}
