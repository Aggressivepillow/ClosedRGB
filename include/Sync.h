#pragma once

#include <string>
#include <vector>
#include <set>
#include <cstdint>

enum class DevicePosition {
    Front,
    Rear,
    Left,
    Right,
    Top,
    Bottom,
    Center
};

struct SyncGroup {
    std::string name;
    std::set<int> deviceIndices;
    std::string effectName;
    float speed = 1.0f;
    float brightness = 1.0f;
};

struct SpatialNode {
    int deviceIndex;
    DevicePosition position;
    float x = 0.0f;   // 0-1 normalized
    float y = 0.0f;
};

class SyncManager {
public:
    void AddGroup(const SyncGroup& group);
    void RemoveGroup(const std::string& name);
    const std::vector<SyncGroup>& GetGroups() const { return groups_; }

    void SetPosition(int deviceIndex, DevicePosition pos, float x, float y);
    SpatialNode GetPosition(int deviceIndex) const;

    // Shared timeline (seconds since start)
    float GetSharedTime() const;
    void Advance(float deltaSeconds);

private:
    std::vector<SyncGroup> groups_;
    std::vector<SpatialNode> spatial_;
    float sharedTime_ = 0.0f;
};
