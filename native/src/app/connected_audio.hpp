#pragma once

#include <SDL3/SDL_audio.h>

namespace waffle::connected {

class TimelineAudio {
public:
    TimelineAudio() = default;
    ~TimelineAudio();
    TimelineAudio(const TimelineAudio&) = delete;
    TimelineAudio& operator=(const TimelineAudio&) = delete;

    void toggle();
    void update(double viewed, int rate);
    void stop();
    void removed(SDL_AudioDeviceID device);
    void added();
    bool enabled() const { return enabled_; }
    bool available() const { return stream_ != nullptr; }
    bool playing() const { return rate_ != 0; }
    SDL_AudioDeviceID device() const { return stream_ ? SDL_GetAudioStreamDevice(stream_) : 0; }

private:
    void open();
    void close();
    void fill(int frames, int rate);
    SDL_AudioStream* stream_{};
    double nextSecond_{};
    int rate_{}, fadeIn_{};
    bool enabled_{}, initialized_{};
};

}
