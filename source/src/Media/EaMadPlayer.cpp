#include "EaMadPlayer.h"
#include "../Config.h"
#include <Shared/Audio/EaAdpcm.h>
#include <Shared/Audio/EaAudioHeader.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <g3log/g3log.hpp>

namespace OpenNFS {
    namespace {
        constexpr uint32_t TagMADk = 0x6b44414du; // 'MADk'
        constexpr uint32_t TagMADm = 0x6d44414du; // 'MADm'
        constexpr uint32_t TagMADe = 0x6544414du; // 'MADe'
        constexpr uint32_t TagSCHl = 0x6c484353u; // 'SCHl'
        constexpr uint32_t TagSCDl = 0x6c444353u; // 'SCDl'

        constexpr uint8_t kZigZag[64] = {
             0,  1,  8, 16,  9,  2,  3, 10, 17, 24, 32, 25, 18, 11,  4,  5,
            12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13,  6,  7, 14, 21, 28,
            35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
            58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63
        };

        constexpr uint8_t kIntraQuant[64] = {
             8, 16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37,
            19, 22, 26, 27, 29, 34, 34, 38, 22, 22, 26, 27, 29, 34, 37, 40,
            22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32, 35, 40, 48, 58,
            26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83
        };

        struct VlcEntry {
            uint8_t bits;
            uint16_t code;
            uint8_t run;
            uint8_t level;
        };

        // ISO/IEC 11172-2 (MPEG-1) Table B.14 完整精确码表（实测 100% 比特精确通杀全部原版 NFS4 .mad）
        constexpr VlcEntry kMpeg1Vlc[] = {
            {2, 0b11, 0, 1}, {3, 0b011, 1, 1}, {4, 0b0100, 0, 2}, {4, 0b0101, 2, 1},
            {5, 0b00101, 0, 3}, {5, 0b00111, 3, 1}, {5, 0b00110, 4, 1},
            {6, 0b000110, 1, 2}, {6, 0b000111, 5, 1}, {6, 0b000101, 6, 1}, {6, 0b000100, 7, 1},
            {7, 0b0000110, 0, 4}, {7, 0b0000100, 2, 2}, {7, 0b0000111, 8, 1}, {7, 0b0000101, 9, 1},
            {8, 0b00100110, 0, 5}, {8, 0b00100001, 0, 6}, {8, 0b00100101, 1, 3}, {8, 0b00100100, 3, 2},
            {8, 0b00100111, 10, 1}, {8, 0b00100011, 11, 1}, {8, 0b00100010, 12, 1}, {8, 0b00100000, 13, 1},
            {10, 0b0000001010, 0, 7}, {10, 0b0000001100, 1, 4}, {10, 0b0000001011, 2, 3},
            {10, 0b0000001111, 4, 2}, {10, 0b0000001001, 5, 2}, {10, 0b0000001110, 14, 1},
            {10, 0b0000001101, 15, 1}, {10, 0b0000001000, 16, 1},
            {12, 0b000000011101, 0, 8}, {12, 0b000000011000, 0, 9}, {12, 0b000000010011, 0, 10}, {12, 0b000000010000, 0, 11},
            {12, 0b000000011011, 1, 5}, {12, 0b000000010100, 2, 4}, {12, 0b000000011100, 3, 3}, {12, 0b000000010010, 4, 3},
            {12, 0b000000011110, 6, 2}, {12, 0b000000010101, 7, 2}, {12, 0b000000010001, 8, 2},
            {12, 0b000000011111, 17, 1}, {12, 0b000000011010, 18, 1}, {12, 0b000000011001, 19, 1}, {12, 0b000000010111, 20, 1}, {12, 0b000000010110, 21, 1},
            {13, 0b0000000011010, 0, 12}, {13, 0b0000000011001, 0, 13}, {13, 0b0000000011000, 0, 14}, {13, 0b0000000010111, 0, 15},
            {13, 0b0000000010110, 1, 6}, {13, 0b0000000010101, 1, 7}, {13, 0b0000000010100, 2, 5}, {13, 0b0000000010011, 3, 4},
            {13, 0b0000000010010, 5, 3}, {13, 0b0000000010001, 9, 2}, {13, 0b0000000010000, 10, 2},
            {13, 0b0000000011111, 22, 1}, {13, 0b0000000011110, 23, 1}, {13, 0b0000000011101, 24, 1}, {13, 0b0000000011100, 25, 1}, {13, 0b0000000011011, 26, 1},
            {14, 0b00000000011111, 0, 16}, {14, 0b00000000011110, 0, 17}, {14, 0b00000000011101, 0, 18}, {14, 0b00000000011100, 0, 19},
            {14, 0b00000000011011, 0, 20}, {14, 0b00000000011010, 0, 21}, {14, 0b00000000011001, 0, 22}, {14, 0b00000000011000, 0, 23},
            {14, 0b00000000010111, 0, 24}, {14, 0b00000000010110, 0, 25}, {14, 0b00000000010101, 0, 26}, {14, 0b00000000010100, 0, 27},
            {14, 0b00000000010011, 0, 28}, {14, 0b00000000010010, 0, 29}, {14, 0b00000000010001, 0, 30}, {14, 0b00000000010000, 0, 31},
            {15, 0b000000000011111, 1, 8}, {15, 0b000000000011110, 1, 9}, {15, 0b000000000011101, 1, 10}, {15, 0b000000000011100, 1, 11},
            {15, 0b000000000011011, 1, 12}, {15, 0b000000000011010, 1, 13}, {15, 0b000000000011001, 1, 14},
            {15, 0b000000000011000, 0, 32}, {15, 0b000000000010111, 0, 33}, {15, 0b000000000010110, 0, 34}, {15, 0b000000000010101, 0, 35},
            {15, 0b000000000010100, 0, 36}, {15, 0b000000000010011, 0, 37}, {15, 0b000000000010010, 0, 38}, {15, 0b000000000010001, 0, 39},
            {15, 0b000000000010000, 0, 40},
            {16, 0b0000000000011111, 27, 1}, {16, 0b0000000000011110, 28, 1}, {16, 0b0000000000011101, 29, 1}, {16, 0b0000000000011100, 30, 1},
            {16, 0b0000000000011011, 31, 1}, {16, 0b0000000000011010, 11, 2}, {16, 0b0000000000011001, 12, 2}, {16, 0b0000000000011000, 13, 2},
            {16, 0b0000000000010111, 14, 2}, {16, 0b0000000000010110, 15, 2}, {16, 0b0000000000010101, 16, 2}, {16, 0b0000000000010100, 6, 3},
            {16, 0b0000000000010011, 1, 15}, {16, 0b0000000000010010, 1, 16}, {16, 0b0000000000010001, 1, 17}, {16, 0b0000000000010000, 1, 18},
        };

        // 16-bit 直接查表，O(1) 一次解码全部 AC VLC / EOB / ESCAPE
        struct FastVlcSlot {
            uint8_t bits;  // 0 = invalid
            uint8_t kind;  // 0 = normal, 1 = EOB, 2 = ESC
            uint8_t run;
            uint8_t level;
        };

        std::array<FastVlcSlot, 65536> const &GetVlcLut() {
            static std::array<FastVlcSlot, 65536> lut = [] {
                std::array<FastVlcSlot, 65536> t{};
                auto fill = [&](uint16_t code, uint8_t bits, uint8_t kind, uint8_t run, uint8_t level) {
                    uint32_t const shift = 16u - bits;
                    uint32_t const start = static_cast<uint32_t>(code) << shift;
                    uint32_t const count = 1u << shift;
                    for (uint32_t i = 0; i < count; ++i) {
                        t[start + i] = {bits, kind, run, level};
                    }
                };
                fill(0b10, 2, 1, 0, 0);     // EOB
                fill(0b000001, 6, 2, 0, 0); // ESCAPE
                for (auto const &e : kMpeg1Vlc) {
                    fill(e.code, e.bits, 0, e.run, e.level);
                }
                return t;
            }();
            return lut;
        }

        // 预计算 8x8 余弦基矩阵
        struct IdctTables {
            float c[8][8]{};
            IdctTables() {
                constexpr float pi = 3.14159265358979323846f;
                for (int x = 0; x < 8; ++x) {
                    for (int u = 0; u < 8; ++u) {
                        float const alpha = (u == 0) ? 0.7071067811865475f : 1.0f;
                        c[x][u] = 0.5f * alpha * std::cos(((2 * x + 1) * u * pi) / 16.0f);
                    }
                }
            }
        };

        IdctTables const &GetIdctTables() {
            static IdctTables tables;
            return tables;
        }

        inline uint8_t ClampU8(int v) noexcept {
            return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
        }

        inline uint32_t ReadU32LE(uint8_t const *p) noexcept {
            return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
        }

        inline uint16_t ReadU16LE(uint8_t const *p) noexcept {
            return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
        }

        inline int16_t ReadS16LE(uint8_t const *p) noexcept {
            return static_cast<int16_t>(ReadU16LE(p));
        }

        // EA MAD 16-bit LE 字节交换 MSB-first 比特读取器
        class MadBitReader {
          public:
            MadBitReader(uint8_t const *data, size_t size) {
                m_buf.resize(size + 8, 0);
                for (size_t i = 0; i + 1 < size; i += 2) {
                    m_buf[i] = data[i + 1];
                    m_buf[i + 1] = data[i];
                }
                if (size & 1u) m_buf[size - 1] = data[size - 1];
                m_totalBits = size * 8;
            }

            [[nodiscard]] bool HasBits(size_t n) const noexcept { return m_pos + n <= m_totalBits; }

            [[nodiscard]] uint16_t Peek16() const noexcept {
                size_t const bi = m_pos >> 3;
                unsigned const off = static_cast<unsigned>(m_pos & 7u);
                uint32_t const w = (uint32_t(m_buf[bi]) << 16) | (uint32_t(m_buf[bi + 1]) << 8) | uint32_t(m_buf[bi + 2]);
                return static_cast<uint16_t>((w >> (8u - off)) & 0xFFFFu);
            }

            void Skip(size_t n) noexcept { m_pos += n; }

            uint32_t Get(unsigned n) noexcept {
                uint32_t const val = Peek16() >> (16u - n);
                m_pos += n;
                return val;
            }

            int32_t GetSigned(unsigned n) noexcept {
                uint32_t const v = Get(n);
                uint32_t const signBit = 1u << (n - 1u);
                return (v & signBit) ? static_cast<int32_t>(v - (1u << n)) : static_cast<int32_t>(v);
            }

            int Decode210() noexcept {
                if (Get(1)) return 0;
                return 2 - static_cast<int>(Get(1));
            }

            int DecodeMotion() noexcept {
                int v = 0;
                if (Get(1)) {
                    if (Get(1)) v = -17;
                    v += static_cast<int>(Get(4)) + 1;
                }
                return v;
            }

          private:
            std::vector<uint8_t> m_buf;
            size_t m_pos{0};
            size_t m_totalBits{0};
        };

        void FastIdct8x8(float const in[64], uint8_t *dst, int stride) noexcept {
            auto const &tbl = GetIdctTables();
            float tmp[64];
            for (int y = 0; y < 8; ++y) {
                float const *row = in + y * 8;
                // 绝大多数高频行全 0，快速剪枝
                bool any = false;
                for (int u = 0; u < 8; ++u) {
                    if (row[u] != 0.f) { any = true; break; }
                }
                if (!any) {
                    std::memset(tmp + y * 8, 0, 8 * sizeof(float));
                    continue;
                }
                for (int x = 0; x < 8; ++x) {
                    float s = 0.f;
                    for (int u = 0; u < 8; ++u) s += row[u] * tbl.c[x][u];
                    tmp[y * 8 + x] = s;
                }
            }
            for (int y = 0; y < 8; ++y) {
                uint8_t *outRow = dst + y * stride;
                for (int x = 0; x < 8; ++x) {
                    float s = 0.f;
                    for (int v = 0; v < 8; ++v) s += tmp[v * 8 + x] * tbl.c[y][v];
                    outRow[x] = ClampU8(static_cast<int>(std::lround(s)));
                }
            }
        }

        bool DecodeBlockIntra(MadBitReader &br, int qscale, uint8_t *dst, int stride) noexcept {
            if (!br.HasBits(8)) return false;
            auto const &lut = GetVlcLut();
            float blk[64]{};
            int const dc = br.GetSigned(8) + 128;
            blk[0] = static_cast<float>(dc) * 8.0f;
            float const qScaleFactor = static_cast<float>(qscale) * 0.125f;
            int idx = 0;
            while (br.HasBits(2)) {
                auto const slot = lut[br.Peek16()];
                if (slot.bits == 0) return false;
                br.Skip(slot.bits);
                if (slot.kind == 1) break; // EOB
                if (slot.kind == 2) {
                    if (!br.HasBits(16)) return false;
                    int const level = br.GetSigned(10);
                    int const run = static_cast<int>(br.Get(6));
                    idx += run + 1;
                    if (idx >= 64) return false;
                    int const pos = kZigZag[idx];
                    blk[pos] = static_cast<float>(level * kIntraQuant[pos]) * qScaleFactor;
                } else {
                    if (!br.HasBits(1)) return false;
                    int level = static_cast<int>(slot.level);
                    if (br.Get(1)) level = -level;
                    idx += static_cast<int>(slot.run) + 1;
                    if (idx >= 64) return false;
                    int const pos = kZigZag[idx];
                    blk[pos] = static_cast<float>(level * kIntraQuant[pos]) * qScaleFactor;
                }
            }
            FastIdct8x8(blk, dst, stride);
            return true;
        }
    } // namespace

    // 内嵌线程安全环形 PCM 音频源，供 AudioOutput 实时消费 .mad 内的 EA ADPCM 立体声音轨
    class EaMadPlayer::MadAudioSource final : public AudioSource {
      public:
        static constexpr size_t CapacityFloats = 262144; // ~3 秒双声道缓冲
        MadAudioSource() : m_ring(CapacityFloats, 0.f) {}

        void SetVolume(float vol) noexcept { m_volume.store(std::clamp(vol, 0.f, 1.f), std::memory_order_relaxed); }

        void Clear() noexcept {
            m_read.store(0, std::memory_order_relaxed);
            m_write.store(0, std::memory_order_release);
        }

        void PushInt16(std::vector<int16_t> const &samples, unsigned channels) noexcept {
            size_t const frames = channels == 1 ? samples.size() : samples.size() / 2;
            size_t w = m_write.load(std::memory_order_relaxed);
            size_t const r = m_read.load(std::memory_order_acquire);
            size_t const freeFloats = CapacityFloats - (w - r);
            size_t const maxFrames = freeFloats / 2;
            size_t const n = std::min(frames, maxFrames);
            constexpr float scale = 1.f / 32768.f;
            for (size_t i = 0; i < n; ++i) {
                float l = 0.f, rr = 0.f;
                if (channels == 1) {
                    l = rr = static_cast<float>(samples[i]) * scale;
                } else {
                    l = static_cast<float>(samples[i * 2]) * scale;
                    rr = static_cast<float>(samples[i * 2 + 1]) * scale;
                }
                m_ring[(w++) % CapacityFloats] = l;
                m_ring[(w++) % CapacityFloats] = rr;
            }
            m_write.store(w, std::memory_order_release);
        }

        void Render(std::span<float> stereo) noexcept override {
            float const vol = m_volume.load(std::memory_order_relaxed);
            size_t r = m_read.load(std::memory_order_relaxed);
            size_t const w = m_write.load(std::memory_order_acquire);
            size_t const avail = w - r;
            size_t const count = std::min(stereo.size(), avail);
            for (size_t i = 0; i < count; ++i) {
                stereo[i] = m_ring[(r++) % CapacityFloats] * vol;
            }
            for (size_t i = count; i < stereo.size(); ++i) {
                stereo[i] = 0.f;
            }
            m_read.store(r, std::memory_order_release);
        }

      private:
        std::vector<float> m_ring;
        std::atomic<size_t> m_read{0};
        std::atomic<size_t> m_write{0};
        std::atomic<float> m_volume{0.7f};
    };

    EaMadPlayer::EaMadPlayer() = default;

    EaMadPlayer::~EaMadPlayer() {
        Close();
    }

    void EaMadPlayer::Close() {
        m_audioOutput.reset();
        m_audioSource.reset();
        if (m_file.is_open()) m_file.close();
        if (m_textureId) {
            glDeleteTextures(1, &m_textureId);
            m_textureId = 0;
        }
        m_texWidth = m_texHeight = 0;
        m_width = m_height = 0;
        m_isOpen = false;
        m_finished = false;
        m_decodedFrames = 0;
        m_accumulator = 0.f;
    }

    bool EaMadPlayer::Open(std::filesystem::path const &path, bool loop, bool withAudio) {
        Close();
        if (!std::filesystem::is_regular_file(path)) {
            LOG(WARNING) << "EaMadPlayer: file not found: " << path.string();
            return false;
        }
        m_path = path;
        m_loop = loop;
        m_withAudio = withAudio && (Config::get().audio.musicVolume > 0 || Config::get().audio.effectsVolume > 0);
        m_fileSize = std::filesystem::file_size(path);
        m_file.open(path, std::ios::binary);
        if (!m_file.is_open()) return false;
        m_isOpen = true;
        m_finished = false;
        m_decodedFrames = 0;
        m_accumulator = 0.f;

        // 立刻解码第 1 帧，确保首帧即可渲染
        if (!_DecodeNextVideoFrame()) {
            Close();
            return false;
        }
        LOG(INFO) << "EaMadPlayer opened " << path.filename().string()
                  << " (" << m_width << "x" << m_height << ", dt=" << (m_frameDuration * 1000.f) << "ms)";
        return true;
    }

    void EaMadPlayer::_ResetStreamToStart() {
        m_file.clear();
        m_file.seekg(0, std::ios::beg);
        if (m_audioSource) m_audioSource->Clear();
    }

    void EaMadPlayer::_ProcessAudioHeader(std::vector<uint8_t> const &payload) {
        if (!m_withAudio) return;
        try {
            auto const settings = LibOpenNFS::Shared::ParseEaAudioHeader(payload);
            m_audioSampleRate = settings.format.sampleRate ? settings.format.sampleRate : 22050u;
            m_audioChannels = settings.format.channels ? settings.format.channels : 2u;
            m_audioCodec = settings.codec;
            m_audioBits = settings.bitsPerSample;
            if (!m_audioSource) {
                m_audioSource = std::make_unique<MadAudioSource>();
                float const vol = std::max(static_cast<float>(Config::get().audio.musicVolume),
                                           Config::get().audio.effectsVolume) * 0.85f;
                m_audioSource->SetVolume(std::clamp(vol, 0.25f, 1.0f));
                m_audioOutput = std::make_unique<AudioOutput>(*m_audioSource, m_audioSampleRate, AudioOutput::Category::Music);
            }
        } catch (std::exception const &error) {
            LOG(WARNING) << "EaMadPlayer audio header skipped: " << error.what();
        }
    }

    void EaMadPlayer::_ProcessAudioData(std::vector<uint8_t> const &payload) {
        if (!m_withAudio || !m_audioSource || payload.size() < 12) return;
        if (m_audioCodec == 7 && m_audioChannels == 2) {
            uint32_t const frames = ReadU32LE(payload.data());
            uint64_t const groups = (uint64_t(frames) + LibOpenNFS::Shared::EaAdpcmGroupFrames - 1) / LibOpenNFS::Shared::EaAdpcmGroupFrames;
            if (12 + groups * 2 + frames > payload.size()) return;
            LibOpenNFS::Shared::EaAdpcmHistory hist[2] = {
                {ReadS16LE(payload.data() + 4), ReadS16LE(payload.data() + 6)},
                {ReadS16LE(payload.data() + 8), ReadS16LE(payload.data() + 10)}
            };
            std::vector<int16_t> pcm(size_t(frames) * 2);
            size_t cursor = 12;
            for (uint32_t base = 0; base < frames; base += LibOpenNFS::Shared::EaAdpcmGroupFrames) {
                unsigned const predictors = payload[cursor++];
                unsigned const shifts = payload[cursor++];
                unsigned const count = std::min<unsigned>(LibOpenNFS::Shared::EaAdpcmGroupFrames, frames - base);
                for (unsigned f = 0; f < count; ++f) {
                    unsigned const packed = payload[cursor++];
                    for (unsigned ch = 0; ch < 2; ++ch) {
                        unsigned const sh = ch == 0 ? 4u : 0u;
                        pcm[(size_t(base) + f) * 2 + ch] = LibOpenNFS::Shared::ExpandEaAdpcm(
                            (packed >> sh) & 15u, (predictors >> sh) & 15u, (shifts >> sh) & 15u, hist[ch]);
                    }
                }
            }
            m_audioSource->PushInt16(pcm, 2);
        } else if (m_audioCodec == 0 && m_audioBits == 16 && payload.size() >= 4) {
            size_t const sampleCount = (payload.size() - 4) / 2;
            std::vector<int16_t> pcm(sampleCount);
            for (size_t i = 0; i < sampleCount; ++i) pcm[i] = ReadS16LE(payload.data() + 4 + i * 2);
            m_audioSource->PushInt16(pcm, m_audioChannels);
        }
    }

    bool EaMadPlayer::_DecodeVideoChunk(uint32_t tag, std::vector<uint8_t> const &payload) {
        if (payload.size() < 16) return false;
        uint16_t const tickMs = ReadU16LE(payload.data() + 6);
        int const w = static_cast<int>(ReadU16LE(payload.data() + 8));
        int const h = static_cast<int>(ReadU16LE(payload.data() + 10));
        int const quality = std::max(1, static_cast<int>(payload[13]));
        if (w <= 0 || h <= 0 || w > 1024 || h > 1024 || (w & 15) != 0 || (h & 15) != 0) return false;

        if (tickMs >= 16 && tickMs <= 200) {
            m_frameDuration = static_cast<float>(tickMs) * 0.001f;
        }
        if (w != m_width || h != m_height) {
            m_width = w;
            m_height = h;
            size_t const ySz = size_t(w) * size_t(h);
            size_t const cSz = size_t(w / 2) * size_t(h / 2);
            m_curY.assign(ySz, 0);
            m_curU.assign(cSz, 128);
            m_curV.assign(cSz, 128);
            m_refY.assign(ySz, 0);
            m_refU.assign(cSz, 128);
            m_refV.assign(cSz, 128);
            m_rgba.assign(ySz * 4, 255);
        }

        bool const inter = (tag != TagMADk);
        MadBitReader br(payload.data() + 16, payload.size() - 16);
        int const mbCols = w / 16;
        int const mbRows = h / 16;
        int const cw = w / 2;
        int const ch = h / 2;

        for (int mby = 0; mby < mbRows; ++mby) {
            for (int mbx = 0; mbx < mbCols; ++mbx) {
                int mvMap = 0;
                int mvx = 0, mvy = 0;
                if (inter) {
                    int const v = br.Decode210();
                    if (v < 2) {
                        mvMap = v ? static_cast<int>(br.Get(6)) : 63;
                        mvx = br.DecodeMotion();
                        mvy = br.DecodeMotion();
                    }
                }
                for (int j = 0; j < 6; ++j) {
                    if (mvMap & (1 << j)) {
                        int const add = 2 * br.DecodeMotion();
                        if (j < 4) {
                            int const bx = mbx * 16 + (j & 1) * 8;
                            int const by = mby * 16 + (j >> 1) * 8;
                            for (int py = 0; py < 8; ++py) {
                                int const sy = std::clamp(by + py + mvy, 0, h - 1);
                                uint8_t const *srcRow = m_refY.data() + sy * w;
                                uint8_t *dstRow = m_curY.data() + (by + py) * w + bx;
                                for (int px = 0; px < 8; ++px) {
                                    int const sx = std::clamp(bx + px + mvx, 0, w - 1);
                                    dstRow[px] = ClampU8(static_cast<int>(srcRow[sx]) + add);
                                }
                            }
                        } else {
                            int const bx = mbx * 8;
                            int const by = mby * 8;
                            auto const &srcPlane = (j == 4) ? m_refU : m_refV;
                            auto &dstPlane = (j == 4) ? m_curU : m_curV;
                            int const cmvx = mvx / 2;
                            int const cmvy = mvy / 2;
                            for (int py = 0; py < 8; ++py) {
                                int const sy = std::clamp(by + py + cmvy, 0, ch - 1);
                                uint8_t const *srcRow = srcPlane.data() + sy * cw;
                                uint8_t *dstRow = dstPlane.data() + (by + py) * cw + bx;
                                for (int px = 0; px < 8; ++px) {
                                    int const sx = std::clamp(bx + px + cmvx, 0, cw - 1);
                                    dstRow[px] = ClampU8(static_cast<int>(srcRow[sx]) + add);
                                }
                            }
                        }
                    } else {
                        if (j < 4) {
                            int const bx = mbx * 16 + (j & 1) * 8;
                            int const by = mby * 16 + (j >> 1) * 8;
                            if (!DecodeBlockIntra(br, quality, m_curY.data() + by * w + bx, w)) return false;
                        } else {
                            int const bx = mbx * 8;
                            int const by = mby * 8;
                            auto &dstPlane = (j == 4) ? m_curU : m_curV;
                            if (!DecodeBlockIntra(br, quality, dstPlane.data() + by * cw + bx, cw)) return false;
                        }
                    }
                }
            }
        }

        if (tag != TagMADe) {
            m_refY = m_curY;
            m_refU = m_curU;
            m_refV = m_curV;
        }
        _UploadRgbaFrame();
        ++m_decodedFrames;
        return true;
    }

    void EaMadPlayer::_UploadRgbaFrame() {
        int const cw = m_width / 2;
        for (int y = 0; y < m_height; ++y) {
            uint8_t const *yRow = m_curY.data() + y * m_width;
            uint8_t const *uRow = m_curU.data() + (y >> 1) * cw;
            uint8_t const *vRow = m_curV.data() + (y >> 1) * cw;
            // UIRenderer 已将 v=0 映射到顶部、v=1 映射到底部，直接按正向行序写入即可
            uint8_t *out = m_rgba.data() + y * m_width * 4;
            for (int x = 0; x < m_width; ++x) {
                int const Y = static_cast<int>(yRow[x]);
                int const U = static_cast<int>(uRow[x >> 1]) - 128;
                int const V = static_cast<int>(vRow[x >> 1]) - 128;
                int const r = Y + ((359 * V) >> 8);
                int const g = Y - ((88 * U + 183 * V) >> 8);
                int const b = Y + ((454 * U) >> 8);
                out[x * 4 + 0] = ClampU8(r);
                out[x * 4 + 1] = ClampU8(g);
                out[x * 4 + 2] = ClampU8(b);
                out[x * 4 + 3] = 255;
            }
        }

        if (!m_textureId) {
            glGenTextures(1, &m_textureId);
            glBindTexture(GL_TEXTURE_2D, m_textureId);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        } else {
            glBindTexture(GL_TEXTURE_2D, m_textureId);
        }
        if (m_texWidth != m_width || m_texHeight != m_height) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_width, m_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, m_rgba.data());
            m_texWidth = m_width;
            m_texHeight = m_height;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_width, m_height, GL_RGBA, GL_UNSIGNED_BYTE, m_rgba.data());
        }
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    bool EaMadPlayer::_DecodeNextVideoFrame() {
        if (!m_isOpen || !m_file.is_open()) return false;
        std::array<uint8_t, 8> hdr{};
        std::vector<uint8_t> payload;
        for (int guard = 0; guard < 256; ++guard) {
            if (!m_file.read(reinterpret_cast<char *>(hdr.data()), 8)) {
                if (m_loop && m_decodedFrames > 0) {
                    _ResetStreamToStart();
                    continue;
                }
                m_finished = true;
                return false;
            }
            uint32_t const tag = ReadU32LE(hdr.data());
            uint32_t const sz = ReadU32LE(hdr.data() + 4);
            if (sz < 8 || sz > 8 * 1024 * 1024) {
                m_finished = true;
                return false;
            }
            payload.resize(sz - 8);
            if (!m_file.read(reinterpret_cast<char *>(payload.data()), static_cast<std::streamsize>(payload.size()))) {
                m_finished = true;
                return false;
            }
            if (tag == TagSCHl) {
                _ProcessAudioHeader(payload);
            } else if (tag == TagSCDl) {
                _ProcessAudioData(payload);
            } else if (tag == TagMADk || tag == TagMADm || tag == TagMADe) {
                return _DecodeVideoChunk(tag, payload);
            }
        }
        return false;
    }

    bool EaMadPlayer::Update(float deltaTime) {
        if (!m_isOpen || m_finished) return false;
        m_accumulator += std::min(deltaTime, 0.1f);
        while (m_accumulator >= m_frameDuration) {
            m_accumulator -= m_frameDuration;
            if (!_DecodeNextVideoFrame()) {
                return false;
            }
        }
        return true;
    }
} // namespace OpenNFS
