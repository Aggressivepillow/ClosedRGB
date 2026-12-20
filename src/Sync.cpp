#include "Sync.h"
#include <algorithm>
#include "Logger.h"

void SyncManager::AddGroup(const SyncGroup& group) {
    groups_.push_back(group);
    LOG_INFO("Sync group added: " << group.name);
}

void SyncManager::RemoveGroup(const std::string& name) {
    groups_.erase(std::remove_if(groups_.begin(), groups_.end(),
        [&](const SyncGroup& g) { return g.name == name; }), groups_.end());
}

void SyncManager::SetPosition(int deviceIndex, DevicePosition pos, float x, float y) {
    for (auto& node : spatial_) {
        if (node.deviceIndex == deviceIndex) {
            node.position = pos;
            node.x = x;
            node.y = y;
            return;
        }
    }
    SpatialNode n;
    n.deviceIndex = deviceIndex;
    n.position = pos;
    n.x = x;
    n.y = y;
    spatial_.push_back(n);
}

SpatialNode SyncManager::GetPosition(int deviceIndex) const {
    for (const auto& node : spatial_) {
        if (node.deviceIndex == deviceIndex) return node;
    }
    SpatialNode empty;
    empty.deviceIndex = deviceIndex;
    empty.position = DevicePosition::Center;
    return empty;
}

float SyncManager::GetSharedTime() const {
    return sharedTime_;
}

void SyncManager::Advance(float deltaSeconds) {
    sharedTime_ += deltaSeconds;
}
