// SPDX-License-Identifier: MIT
#pragma once
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <nlohmann/json_fwd.hpp>
namespace mrr::startup {
using Clock = std::chrono::steady_clock;
class Timeline {
  public:
    Timeline();
    ~Timeline();
    Timeline(const Timeline &) = delete;
    void reset(std::string application);
    void interval(std::string name, Clock::time_point begin, Clock::time_point end, bool failed);
    void mark(std::string name);
    void note(std::string name, const nlohmann::json &value);
    nlohmann::json report() const;
    void exportNew(const std::filesystem::path &) const;
  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
Timeline &timeline();
class Scope {
  public:
    explicit Scope(std::string name, Timeline &target = timeline());
    ~Scope();
    Scope(const Scope &) = delete;
  private:
    Timeline &target_;
    std::string name_;
    Clock::time_point begin_;
    int exceptions_{};
};
} // namespace mrr::startup
