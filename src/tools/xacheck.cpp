// sims — tool: xacheck <file.far>...: every XA sound streamed (audio/WavFile.h XaStream) must equal files/XA/XAFile. Host only.
#include "audio/WavFile.h"
#include "files/FAR1/FAR1Archive.h"
#include "files/FilePool.h"
#include "files/XA/XAFile.h"
#include <cstdio>
#include <cstring>
int main(int argc, char** argv) {
    int n = 0, bad = 0;
    for (int a = 1; a < argc; a++) {
        std::unique_ptr<FSO::Files::FAR1::FAR1Archive> far;
        try { far.reset(new FSO::Files::FAR1::FAR1Archive(argv[a], false)); } catch (...) { continue; }
        for (auto& e : far->GetAllFarEntries()) {
            std::vector<uint8_t> d;
            if (!FSO::Files::FilePool::ReadAt(argv[a], e.DataOffset, e.DataLength, d) || d.size() < 25 || d[0] != 'X' || d[1] != 'A') continue;
            FSO::Files::XA::XAFile whole(d);
            for (int way = 0; way < 2; way++) {
                auto s = way ? simaudio::XaStream::Open(argv[a], (long)e.DataOffset, (long)e.DataLength)
                             : simaudio::XaStream::Open(std::make_shared<const st::pool_vector<uint8_t>>(d.begin(), d.end()));
                bool ok = s != nullptr;
                for (int round = 0; ok && round < 2; round++) { // the second time after Rewind, as a loop plays
                    std::vector<int16_t> out, t(700 * 2);
                    int got; while ((got = s->Read(t.data(), 700)) > 0) out.insert(out.end(), t.begin(), t.begin() + got * s->Channels());
                    size_t w = whole.SampleCount() / whole.Channels() * whole.Channels();
                    ok = out.size() == w && std::memcmp(out.data(), whole.Samples(), w * 2) == 0 && s->Rate() == (int)whole.SampleRate();
                    if (!ok && bad < 5) printf("%s: %zu samples, expected %zu\n", e.Filename.c_str(), out.size(), w);
                    s->Rewind();
                }
                if (!ok) bad++;
            }
            n++;
        }
    }
    printf("%d sounds, %d differ\n", n, bad);
    return bad != 0;
}
