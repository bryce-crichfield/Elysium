#pragma once

#include <functional>
#include <vector>
#include "Interfaces/ITaskService.h"

namespace Elysium::Tests {

// Holds submitted work until the test runs it, so a test can look at what happens meanwhile.
class FakeTaskService : public Services::ITaskService {
   public:
    void Initialize() override {}
    void Shutdown() override {}
    void Update(float) override {}

    void SubmitRaw(std::function<void()> task, std::function<bool()>) override { queued.push_back(std::move(task)); }
    bool IsIdle() const override { return queued.empty(); }

    void RunQueued() {
        std::vector<std::function<void()>> tasks = std::move(queued);
        queued.clear();
        for (auto& task : tasks) task();
    }

    std::vector<std::function<void()>> queued;
};

}  // namespace Elysium::Tests
