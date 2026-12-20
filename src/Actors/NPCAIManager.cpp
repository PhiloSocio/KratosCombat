#include "NPCAIManager.h"
#include "util.h"

NPCAIManager::NPCAIManager() :
    taskManager(std::make_unique<AsyncUtil::TaskManager>())
{
}

void NPCAIManager::Update()
{
    const auto currentTime = AsyncUtil::GameTime::GetEngineTime();
    if (currentTime == lastProcessedTime) {
        return;
    }
    lastProcessedTime = currentTime;

    taskManager->ProcessDelayedTasks();
}
