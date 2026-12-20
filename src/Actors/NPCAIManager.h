#pragma once

#include <memory>

namespace AsyncUtil
{
    class TaskManager;
}

class NPCAIManager
{
public:
    static NPCAIManager& GetSingleton()
    {
        static NPCAIManager* singleton = new NPCAIManager();
        return *singleton;
    }

    [[nodiscard]] AsyncUtil::TaskManager& GetTaskManager() noexcept { return *taskManager; }

    void Update();

private:
    NPCAIManager();
    NPCAIManager(const NPCAIManager&) = delete;
    NPCAIManager(NPCAIManager&&) = delete;
    NPCAIManager& operator=(const NPCAIManager&) = delete;
    NPCAIManager& operator=(NPCAIManager&&) = delete;
    ~NPCAIManager() = default;

    std::unique_ptr<AsyncUtil::TaskManager> taskManager;

    float lastProcessedTime = -1.f;
};
