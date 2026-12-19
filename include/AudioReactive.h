#pragma once

#include "Color.h"
#include <string>

struct AudioBands {
    float bass = 0.0f;    // 0-1
    float mid = 0.0f;
    float treble = 0.0f;
    bool beat = false;
};

class AudioReactiveSource {
public:
    virtual ~AudioReactiveSource() = default;
    virtual AudioBands GetBands() = 0;
};

class StubAudioSource : public AudioReactiveSource {
public:
    AudioBands GetBands() override;
};

class AudioReactiveEffect {
public:
    void SetSource(AudioReactiveSource* source);
    Color Update(float deltaTime);

private:
    AudioReactiveSource* source_ = nullptr;
    float hue_ = 0.0f;
};
