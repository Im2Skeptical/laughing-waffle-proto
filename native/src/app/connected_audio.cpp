#include "connected_audio.hpp"

#include <SDL3/SDL_init.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace waffle::connected {
namespace {

constexpr int sampleRate = 48000, bufferFrames = sampleRate / 40;
constexpr int fadeFrames = sampleRate / 125;
constexpr double loopSeconds = 24, tau = 2 * std::numbers::pi;

double score(double seconds, double cutoff)
{
    const auto t = seconds - std::floor(seconds / loopSeconds) * loopSeconds;
    const auto wave = [cutoff](double hz, double time) {
        // Keep the fast notches from aliasing the upper notes into the bed.
        return hz < cutoff ? std::sin(time * tau * hz) : 0.;
    };
    const auto bed = (wave(55, t) + .38 * wave(82.5, t) + .22 * wave(110, t)) * .022;
    const auto breath = .6 + .4 * std::sin(t * tau / loopSeconds);
    const auto beat = std::fmod(t, 3.);
    const auto bell = cutoff > 220 ? std::exp(-beat * 4) *
        (wave(220, beat) + .35 * wave(327, beat)) * .045 * std::min(1., beat * 100) : 0.;
    const auto wind = (wave(137.5, t) + wave(163.75, t) + wave(181.25, t)) * .004 * breath;
    return bed * breath + bell + wind;
}

}

TimelineAudio::~TimelineAudio()
{
    close();
    if (initialized_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

void TimelineAudio::open()
{
    if (!initialized_) initialized_ = SDL_InitSubSystem(SDL_INIT_AUDIO);
    if (!initialized_) return;
    const SDL_AudioSpec format{SDL_AUDIO_F32, 1, sampleRate};
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, nullptr, nullptr);
}

void TimelineAudio::close()
{
    if (stream_) SDL_DestroyAudioStream(stream_);
    stream_ = nullptr;
    rate_ = 0;
}

void TimelineAudio::toggle()
{
    enabled_ = !enabled_;
    if (enabled_) open();
    else close();
}

void TimelineAudio::stop()
{
    if (!playing()) return;
    rate_ = 0;
    if (!SDL_PauseAudioStreamDevice(stream_) || !SDL_ClearAudioStream(stream_)) close();
}

void TimelineAudio::removed(SDL_AudioDeviceID device)
{
    if (stream_ && this->device() == device) close();
}

void TimelineAudio::added()
{
    if (enabled_ && !stream_) open();
}

void TimelineAudio::fill(int frames, double rate)
{
    std::array<float, bufferFrames> samples;
    const auto step = rate / sampleRate;
    const auto cutoff = .46 / std::abs(step);
    for (int i = 0; i < frames; ++i, nextSecond_ += step) {
        const auto gain = .7 * (1. - static_cast<double>(fadeIn_) / fadeFrames);
        if (fadeIn_ > 0) --fadeIn_;
        samples[static_cast<std::size_t>(i)] = static_cast<float>(gain * score(nextSecond_, cutoff));
    }
    if (!SDL_PutAudioStreamData(stream_, samples.data(), frames * sizeof(float))) close();
}

void TimelineAudio::update(double viewed, double rate)
{
    if (!rate) {
        stop();
        return;
    }
    if (!stream_) return;
    const auto bytes = SDL_GetAudioStreamQueued(stream_);
    if (bytes < 0) {
        close();
        return;
    }
    const auto queued = bytes / static_cast<int>(sizeof(float));
    const auto playingSecond = nextSecond_ - static_cast<double>(queued) * rate_ / sampleRate;
    // A lever drag changes the rate every frame. Re-seek only when the rate
    // moves noticeably, so small adjustments do not restart the fade.
    const bool retuned = (rate_ > 0) != (rate > 0) || std::abs(rate_ - rate) > .05 * std::max(1., std::abs(rate));
    if (retuned || std::abs(std::remainder(playingSecond - viewed, loopSeconds)) > .09) {
        if (!SDL_ClearAudioStream(stream_)) {
            close();
            return;
        }
        rate_ = rate;
        nextSecond_ = viewed;
        fadeIn_ = fadeFrames;
        fill(bufferFrames, rate);
        if (stream_ && !SDL_ResumeAudioStreamDevice(stream_)) close();
    } else if (queued < bufferFrames) fill(bufferFrames - queued, rate);
}

}
