/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims audio — RIFF/WAVE PCM reading (the game's .wav stings/UI sounds, Music/Modes/Load/loadloop.wav)
// and writing (the host backend's capture, the decode tool). Replaces XNA SoundEffect.FromStream for WAV data.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include "audio/SoundBuffer.h"

namespace simaudio {

struct WavInfo {
    int Channels = 0, Rate = 0, Bits = 0, Format = 0;
    size_t DataOffset = 0, DataBytes = 0; // relative to the start of the RIFF data given to ParseWavHeader
};

/// Parses a RIFF/WAVE header (PCM 8/16 bit). False if the data is not a WAV we can play.
bool ParseWavHeader(const uint8_t* data, size_t size, WavInfo& info);

/// Decodes a whole in-memory WAV (8-bit is widened to 16-bit). Null on failure.
std::shared_ptr<SoundBuffer> DecodeWav(const uint8_t* data, size_t size);

/// Streams a PCM WAV from a file region (a loose file, or an entry inside a FAR archive: offset/length).
class WavStream : public AudioStream {
public:
    /// length 0 = to the end of the file.
    static std::unique_ptr<WavStream> Open(const std::string& path, long offset = 0, long length = 0);
    ~WavStream();
    int Channels() const override { return _Info.Channels; }
    int Rate() const override { return _Info.Rate; }
    int Read(int16_t* out, int maxFrames) override;
    bool Rewind() override;
    double DurationSeconds() const override;
    void ReleaseFile() override;
private:
    WavStream() {}
    bool Reopen();       // FIX(sims) HOME: after ReleaseFile, at _Pos
    FILE* _F = nullptr;
    std::string _Path;
    long _Base = 0;      // file offset of the RIFF header
    WavInfo _Info;
    size_t _Pos = 0;     // bytes of sample data consumed
    std::vector<uint8_t> _Tmp;
};

/// FIX(sims) memory: plays a Maxis XA sound (4-bit ADPCM, files/XA) from its packed bytes, block by block. Unpacked in
/// one go a sound takes 4 times its file size: the arcade, guitar and campfire songs 2 to 5 MB each, several at a time.
/// The bytes come from memory (shared with the sample cache) or, for the longest songs, from the archive.
class XaStream : public AudioStream {
public:
    static std::unique_ptr<XaStream> Open(std::shared_ptr<const st::pool_vector<uint8_t>> packed);
    static std::unique_ptr<XaStream> Open(const std::string& path, long offset, long length);
    ~XaStream();
    int Channels() const override { return _Ch; }
    int Rate() const override { return _Rate; }
    int Read(int16_t* out, int maxFrames) override;
    bool Rewind() override;
    double DurationSeconds() const override { return _Rate > 0 ? (double)_Total / _Rate : -1.0; }
    void ReleaseFile() override;
private:
    XaStream() {}
    bool Header(const uint8_t* h, size_t n, size_t length);
    bool NextBlock();
    std::shared_ptr<const st::pool_vector<uint8_t>> _Mem;
    FILE* _F = nullptr;
    std::string _Path;
    long _Base = 0;
    size_t _Length = 0, _Pos = 24;   // packed bytes: all, read
    int _Ch = 1, _Rate = 22050;
    size_t _Total = 0, _Done = 0;    // frames
    int32_t _Cur[2] = { 0, 0 }, _Prev[2] = { 0, 0 };
    int16_t _Block[56];              // one unpacked block: 28 frames
    int _BlockFrames = 0, _BlockPos = 0;
};

/// Writes s16 interleaved PCM as a WAV file. Incremental: Begin, Append..., End (patches the sizes).
class WavWriter {
public:
    bool Begin(const std::string& path, int channels, int rate);
    void Append(const int16_t* samples, size_t frames);
    void End();
    ~WavWriter() { End(); }
    size_t FramesWritten() const { return _Frames; }
private:
    FILE* _F = nullptr;
    int _Channels = 2, _Rate = 32000;
    size_t _Frames = 0;
};

bool WriteWavFile(const std::string& path, const SoundBuffer& buf);

}
