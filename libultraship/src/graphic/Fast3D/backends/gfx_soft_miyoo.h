#pragma once
#ifdef MIYOO
#include "audio/AudioPlayer.h"
#include "libultraship/libultra/controller.h"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

namespace Miyoo {
bool DisplayInit(int width, int height);
void DisplayExit();
void InputInit();
// Adds the state of the physical buttons; the d-pad acts as a softly ramped analog stick
void WritePad(OSContPad* pad);
bool QuitRequested();
void AudioExit();
void RequestQuit();

class AudioPlayer final : public Ship::AudioPlayer {
  public:
    using Ship::AudioPlayer::AudioPlayer;
    ~AudioPlayer();
    void Stop();
    int32_t Buffered() override;
    void Play(const uint8_t* buf, size_t len) override;

  protected:
    bool DoInit() override;

  private:
    void ThreadMain();
    static constexpr int kRing = 16384; // stereo frames, power of two
    std::vector<int16_t> mRing;
    size_t mRead = 0, mWrite = 0; // guarded by mMutex
    std::mutex mMutex;
    std::condition_variable mCv;
    std::thread mThread;
    bool mQuit = false;
};
} // namespace Miyoo
#endif
