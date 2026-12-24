#pragma once
#ifdef USE_SOFTRAST
#include "gfx_window_manager_api.h"
#include <string>
#include <vector>

namespace Fast {
// Minimal window backend for the software renderer.
// Without a display it runs headless. Environment variables for tests:
//   SOFT_SCRIPT="frame:scancode:duration,..."  scripted key presses (LUS scancodes, logic frames)
//   SOFT_DUMP="dir:every"                      write every n-th presented frame as PPM
//   SOFT_MAXFRAMES=n                           quit after n logic frames
//   SOFT_UNTHROTTLED=1                         do not sleep
class GfxWindowBackendSoft final : public GfxWindowBackend {
  public:
    void Init(const char* gameName, const char* apiName, bool startFullScreen, uint32_t width, uint32_t height,
              int32_t posX, int32_t posY) override;
    void Close() override { mIsRunning = false; }
    void SetKeyboardCallbacks(bool (*down)(int), bool (*up)(int), void (*allUp)()) override {
        mOnKeyDown = down;
        mOnKeyUp = up;
        mAllUp = allUp;
    }
    void SetMouseCallbacks(bool (*)(int), bool (*)(int)) override {}
    void SetFullscreenChangedCallback(void (*)(bool)) override {}
    void SetFullscreen(bool) override {}
    void GetActiveWindowRefreshRate(uint32_t* r) override { *r = 60; }
    void SetCursorVisability(bool) override {}
    void SetMousePos(int32_t, int32_t) override {}
    void GetMousePos(int32_t* x, int32_t* y) override { *x = *y = 0; }
    void GetMouseDelta(int32_t* x, int32_t* y) override { *x = *y = 0; }
    void GetMouseWheel(float* x, float* y) override { *x = *y = 0; }
    bool GetMouseState(uint32_t) override { return false; }
    void SetMouseCapture(bool) override {}
    bool IsMouseCaptured() override { return false; }
    void GetDimensions(uint32_t* w, uint32_t* h, int32_t* x, int32_t* y) override {
        *w = mW;
        *h = mH;
        *x = *y = 0;
    }
    void HandleEvents() override;
    bool IsFrameReady() override { return true; }
    void SwapBuffersBegin() override {}
    void SwapBuffersEnd() override {}
    double GetTime() override { return 0; }
    void SetTargetFPS(int fps) override { mTargetFps = fps; }
    void SetMaxFrameLatency(int) override {}
    const char* GetKeyName(int) override { return ""; }
    bool CanDisableVsync() override { return false; }
    bool IsRunning() override { return mIsRunning; }
    void Destroy() override;
    bool IsFullscreen() override { return true; }

  private:
    struct Script {
        int frame, key, duration;
    };
    std::vector<Script> mScript;
    void (*mAllUp)() = nullptr;
    uint32_t mW = 320, mH = 240;
    int mLogicFrame = 0, mMaxFrames = 0;
    int mInputFd = -1;
};
int SoftLogicFrame();
// Waits for the renderer and releases screen and sound
void SoftShutdown();
} // namespace Fast
#endif
