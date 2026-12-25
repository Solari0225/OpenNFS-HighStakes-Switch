#include "AudioOutput.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <stdexcept>
#include <string>

#ifdef __SWITCH__
#include <switch.h>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

namespace OpenNFS {
    namespace {
        std::atomic<float> g_effectsVolume{1.f};
        std::atomic<bool> g_effectsPaused{false};

        constexpr std::uint32_t kSwitchRate = 48000;
        constexpr std::size_t kBufferFrames = 1024; // ~21.3ms, 4096 bytes (0x1000 aligned)
        constexpr std::size_t kBufferBytes = kBufferFrames * 2 * sizeof(std::int16_t);
        constexpr std::size_t kNumBuffers = 2;

        struct Channel {
            AudioSource *source{};
            AudioOutput::Category category{AudioOutput::Category::Effects};
            std::uint32_t sourceRate{kSwitchRate};
            double phase{0.0};
            std::vector<float> srcBuf;
            std::size_t srcFramesAvailable{0};
            std::size_t srcFrameCursor{0};
            float lastL{0.f}, lastR{0.f};
            bool active{true};
        };

        class SwitchAudioMixer {
          public:
            static SwitchAudioMixer &Instance() {
                static SwitchAudioMixer mixer;
                return mixer;
            }

            Channel *Register(AudioSource &source, std::uint32_t sampleRate, AudioOutput::Category category) {
                std::lock_guard<std::mutex> lock(m_mutex);
                if (!m_initialized) {
                    StartBackendLocked();
                }
                if (!m_initialized) {
                    throw std::runtime_error("Switch audout unavailable");
                }
                auto ch = std::make_unique<Channel>();
                ch->source = &source;
                ch->category = category;
                ch->sourceRate = sampleRate > 0 ? sampleRate : kSwitchRate;
                ch->srcBuf.resize(2048 * 2, 0.f);
                Channel *raw = ch.get();
                m_channels.push_back(std::move(ch));
                return raw;
            }

            void Unregister(Channel *ch) {
                std::lock_guard<std::mutex> lock(m_mutex);
                std::erase_if(m_channels, [ch](auto const &ptr) { return ptr.get() == ch; });
            }

            ~SwitchAudioMixer() {
                StopBackend();
            }

          private:
            void StartBackendLocked() {
                Result rc = audoutInitialize();
                if (R_FAILED(rc)) {
                    char msg[96];
                    int n = std::snprintf(msg, sizeof(msg), "[SwitchAudio] audoutInitialize failed: 0x%x\n", rc);
                    if (n > 0) svcOutputDebugString(msg, static_cast<size_t>(n));
                    return;
                }
                rc = audoutStartAudioOut();
                if (R_FAILED(rc)) {
                    char msg[96];
                    int n = std::snprintf(msg, sizeof(msg), "[SwitchAudio] audoutStartAudioOut failed: 0x%x\n", rc);
                    if (n > 0) svcOutputDebugString(msg, static_cast<size_t>(n));
                    audoutExit();
                    return;
                }
                for (std::size_t i = 0; i < kNumBuffers; ++i) {
                    void *mem = aligned_alloc(0x1000, kBufferBytes);
                    if (!mem) {
                        audoutStopAudioOut();
                        audoutExit();
                        return;
                    }
                    std::memset(mem, 0, kBufferBytes);
                    m_buffers[i].next = nullptr;
                    m_buffers[i].buffer = mem;
                    m_buffers[i].buffer_size = kBufferBytes;
                    m_buffers[i].data_size = kBufferBytes;
                    m_buffers[i].data_offset = 0;
                    audoutAppendAudioOutBuffer(&m_buffers[i]);
                }
                m_running.store(true, std::memory_order_relaxed);
                m_initialized = true;
                m_thread = std::thread([this] { AudioThreadLoop(); });
                char okMsg[96];
                int n = std::snprintf(okMsg, sizeof(okMsg), "[SwitchAudio] audout mixer started @ %u Hz\n", kSwitchRate);
                if (n > 0) svcOutputDebugString(okMsg, static_cast<size_t>(n));
            }

            void StopBackend() {
                m_running.store(false, std::memory_order_relaxed);
                if (m_thread.joinable()) m_thread.join();
                if (m_initialized) {
                    audoutStopAudioOut();
                    audoutExit();
                    for (auto &b : m_buffers) {
                        std::free(b.buffer);
                        b.buffer = nullptr;
                    }
                    m_initialized = false;
                }
            }

            static void MixChannel(Channel &ch, std::array<float, kBufferFrames * 2> &mix, float gain) noexcept {
                if (ch.sourceRate == kSwitchRate) {
                    if (ch.srcBuf.size() < kBufferFrames * 2) ch.srcBuf.resize(kBufferFrames * 2);
                    std::span<float> dst{ch.srcBuf.data(), kBufferFrames * 2};
                    ch.source->Render(dst);
                    for (std::size_t i = 0; i < kBufferFrames * 2; ++i) {
                        mix[i] += dst[i] * gain;
                    }
                    return;
                }

                // 任意源采样率（如 22050 / 44100 Hz）实时线性重采样至 48000 Hz
                double const step = static_cast<double>(ch.sourceRate) / static_cast<double>(kSwitchRate);
                constexpr std::size_t kChunkFrames = 512;
                if (ch.srcBuf.size() < kChunkFrames * 2) ch.srcBuf.resize(kChunkFrames * 2);

                auto fetchFrame = [&](float &outL, float &outR) noexcept {
                    if (ch.srcFrameCursor >= ch.srcFramesAvailable) {
                        ch.source->Render(std::span<float>{ch.srcBuf.data(), kChunkFrames * 2});
                        ch.srcFramesAvailable = kChunkFrames;
                        ch.srcFrameCursor = 0;
                    }
                    outL = ch.srcBuf[ch.srcFrameCursor * 2];
                    outR = ch.srcBuf[ch.srcFrameCursor * 2 + 1];
                    ++ch.srcFrameCursor;
                };

                for (std::size_t i = 0; i < kBufferFrames; ++i) {
                    while (ch.phase >= 1.0) {
                        fetchFrame(ch.lastL, ch.lastR);
                        ch.phase -= 1.0;
                    }
                    float nextL = ch.lastL, nextR = ch.lastR;
                    if (ch.srcFrameCursor < ch.srcFramesAvailable) {
                        nextL = ch.srcBuf[ch.srcFrameCursor * 2];
                        nextR = ch.srcBuf[ch.srcFrameCursor * 2 + 1];
                    }
                    float const t = static_cast<float>(ch.phase);
                    float const l = ch.lastL + (nextL - ch.lastL) * t;
                    float const r = ch.lastR + (nextR - ch.lastR) * t;
                    mix[i * 2] += l * gain;
                    mix[i * 2 + 1] += r * gain;
                    ch.phase += step;
                }
            }

            void AudioThreadLoop() {
                // 将音频混音与 ADPCM/重采样线程固定至 Switch 独立应用核心 Core 2，避免与 Core 0 主渲染/物理线程争抢缓存
                svcSetThreadCoreMask(CUR_THREAD_HANDLE, 2, BIT(2));
                std::array<float, kBufferFrames * 2> mix{};
                while (m_running.load(std::memory_order_relaxed)) {
                    AudioOutBuffer *released = nullptr;
                    u32 releasedCount = 0;
                    Result rc = audoutWaitPlayFinish(&released, &releasedCount, 100000000ULL);
                    if (R_FAILED(rc) || !released || releasedCount == 0) {
                        continue;
                    }
                    mix.fill(0.f);
                    bool const paused = g_effectsPaused.load(std::memory_order_relaxed);
                    float const fxGain = g_effectsVolume.load(std::memory_order_relaxed);
                    {
                        std::lock_guard<std::mutex> lock(m_mutex);
                        for (auto &ch : m_channels) {
                            if (!ch || !ch->source) continue;
                            if (ch->category == AudioOutput::Category::Effects && paused) continue;
                            float const gain = (ch->category == AudioOutput::Category::Effects) ? fxGain : 1.0f;
                            MixChannel(*ch, mix, gain);
                        }
                    }
                    auto *out = static_cast<std::int16_t *>(released->buffer);
                    for (std::size_t i = 0; i < kBufferFrames * 2; ++i) {
                        float const s = std::clamp(mix[i], -1.0f, 1.0f);
                        out[i] = static_cast<std::int16_t>(s * 32767.0f);
                    }
                    audoutAppendAudioOutBuffer(released);
                }
            }

            std::mutex m_mutex;
            std::vector<std::unique_ptr<Channel>> m_channels;
            std::array<AudioOutBuffer, kNumBuffers> m_buffers{};
            std::thread m_thread;
            std::atomic<bool> m_running{false};
            bool m_initialized{false};
        };
    } // namespace

    void AudioOutput::SetEffectsPaused(bool paused) { g_effectsPaused.store(paused, std::memory_order_relaxed); }

    void AudioOutput::SetEffectsVolume(float volume) {
        g_effectsVolume.store(std::isfinite(volume) ? std::clamp(volume, 0.f, 1.f) : 0.f, std::memory_order_relaxed);
    }

    struct AudioOutput::Device {
        Channel *channel{};
        ~Device() {
            if (channel) SwitchAudioMixer::Instance().Unregister(channel);
        }
    };

    AudioOutput::AudioOutput(AudioSource &source, std::uint32_t sampleRate, Category category)
        : m_device(std::make_unique<Device>()) {
        m_device->channel = SwitchAudioMixer::Instance().Register(source, sampleRate, category);
    }

    AudioOutput::~AudioOutput() = default;
} // namespace OpenNFS

#else

#include <miniaudio.h>

namespace OpenNFS {
    namespace { std::atomic<float> effectsVolume{1.f}; std::atomic<bool> effectsPaused{false}; }

    void AudioOutput::SetEffectsPaused(bool paused) { effectsPaused.store(paused, std::memory_order_relaxed); }

    void AudioOutput::SetEffectsVolume(float volume) {
        effectsVolume.store(std::isfinite(volume) ? std::clamp(volume, 0.f, 1.f) : 0.f, std::memory_order_relaxed);
    }

    struct AudioOutput::Device {
        AudioSource *source{};
        Category category{};
        ma_device device{};
        bool initialized{};
        ~Device() { if (initialized) ma_device_uninit(&device); }
    };

    AudioOutput::AudioOutput(AudioSource &source,std::uint32_t sampleRate, Category category) : m_device(std::make_unique<Device>()) {
        auto config=ma_device_config_init(ma_device_type_playback);
        config.playback.format=ma_format_f32;
        config.playback.channels=2;
        config.sampleRate=sampleRate;
        m_device->source = &source;
        m_device->category = category;
        config.pUserData=m_device.get();
        config.dataCallback=[](ma_device *device,void *output,void const *,ma_uint32 frames) {
            auto &state = *static_cast<Device *>(device->pUserData);
            std::span<float> samples{static_cast<float *>(output), std::size_t(frames) * 2};
            if (state.category == Category::Effects && effectsPaused.load(std::memory_order_relaxed)) {
                std::fill(samples.begin(), samples.end(), 0.f);
                return; // Freeze sample cursors, including countdown speech.
            }
            state.source->Render(samples);
            if (state.category == Category::Effects) {
                float const gain = effectsVolume.load(std::memory_order_relaxed);
                for (auto &sample : samples) sample *= gain;
            }
        };
        auto result=ma_device_init(nullptr,&config,&m_device->device);
        if (result!=MA_SUCCESS) throw std::runtime_error("Cannot initialize audio output: "+std::to_string(result));
        m_device->initialized=true;
        if (m_device->device.pContext->backend==ma_backend_null) throw std::runtime_error("No physical audio output backend available");
        result=ma_device_start(&m_device->device);
        if (result!=MA_SUCCESS) throw std::runtime_error("Cannot start audio output: "+std::to_string(result));
    }

    AudioOutput::~AudioOutput()=default;
} // namespace OpenNFS
#endif
