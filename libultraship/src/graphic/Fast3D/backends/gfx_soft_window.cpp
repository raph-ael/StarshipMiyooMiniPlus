#ifdef USE_SOFTRAST
#include "gfx_soft_window.h"
#include "gfx_soft.h"
#include "gfx_soft_miyoo.h"
#include "Context.h"
#include "window/Window.h"
#include "window/gui/Gui.h"
#include "controller/controldevice/controller/mapping/keyboard/KeyboardScancodes.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace Fast {
static std::string sDumpDir;
static int sDumpEvery = 0;
static std::atomic<int> sLogicFrame{ 0 };
static int sPresented = 0;

int SoftLogicFrame() { return sLogicFrame; }

static void Present(const uint16_t* px, int w, int h, int stride) {
    if (sDumpEvery > 0 && sPresented % sDumpEvery == 0) {
        char name[512];
        snprintf(name, sizeof(name), "%s/f%05d.ppm", sDumpDir.c_str(), sPresented);
        if (FILE* f = fopen(name, "wb")) {
            fprintf(f, "P6\n%d %d\n255\n", w, h);
            std::vector<uint8_t> row(w * 3);
            for (int y = 0; y < h; y++) {
                for (int x = 0; x < w; x++) {
                    const uint16_t p = px[y * stride + x];
                    row[x * 3] = (p >> 11) * 255 / 31;
                    row[x * 3 + 1] = ((p >> 5) & 63) * 255 / 63;
                    row[x * 3 + 2] = (p & 31) * 255 / 31;
                }
                fwrite(row.data(), 1, row.size(), f);
            }
            fclose(f);
        }
    }
    sPresented++;
}

void GfxWindowBackendSoft::Init(const char*, const char*, bool, uint32_t, uint32_t, int32_t, int32_t) {
    if (const char* s = getenv("SOFT_SCRIPT")) {
        int f, k, d, n;
        while (sscanf(s, "%d:%d:%d%n", &f, &k, &d, &n) == 3) {
            mScript.push_back({ f, k, d });
            s += n;
            if (*s != ',') {
                break;
            }
            s++;
        }
    }
    if (const char* s = getenv("SOFT_DUMP")) {
        sDumpDir = s;
        sDumpEvery = 30;
        const size_t p = sDumpDir.rfind(':');
        if (p != std::string::npos) {
            sDumpEvery = atoi(sDumpDir.c_str() + p + 1);
            sDumpDir.resize(p);
        }
    }
    if (const char* s = getenv("SOFT_MAXFRAMES")) {
        mMaxFrames = atoi(s);
    }
    Soft::SetPresentCallback(Present);
#ifdef MIYOO
    if (!getenv("SOFT_HEADLESS")) {
        if (!Miyoo::DisplayInit(mW, mH)) {
            fprintf(stderr, "[miyoo] cannot open the display\n");
            exit(1);
        }
        Miyoo::InputInit();
    }
#endif
    // Nothing is ever drawn with it, but the game expects an initialized ImGui context
    Ship::GuiWindowInitData data{};
    Ship::Context::GetInstance()->GetWindow()->GetGui()->Init(data);
}

void GfxWindowBackendSoft::HandleEvents() {
    const int f = mLogicFrame++;
    sLogicFrame = mLogicFrame;
    for (const auto& s : mScript) {
        if (f == s.frame) {
            mOnKeyDown(s.key);
        }
        if (f == s.frame + s.duration) {
            mOnKeyUp(s.key);
        }
    }
#ifdef MIYOO
    if (Miyoo::QuitRequested()) {
        Close();
    }
#endif
    if (mMaxFrames && mLogicFrame >= mMaxFrames) {
        Close();
    }
}

void SoftShutdown() {
    Soft::WaitIdle();
#ifdef MIYOO
    Miyoo::AudioExit();
    Miyoo::DisplayExit();
#endif
}

void GfxWindowBackendSoft::Destroy() {
#ifdef MIYOO
    Miyoo::DisplayExit();
#endif
    Soft::SetPresentCallback(nullptr);
}
} // namespace Fast
#endif
