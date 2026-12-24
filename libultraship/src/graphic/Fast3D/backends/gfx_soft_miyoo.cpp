#ifdef MIYOO
// Display, sound and buttons of the Miyoo Mini (Plus), using the SigmaStar MI libraries of its firmware
#include <linux/input.h>
// These names mean something else in libultra
#undef BTN_A
#undef BTN_B
#undef BTN_Z
#undef BTN_START
#undef BTN_L
#undef BTN_R
#include "gfx_soft_miyoo.h"
#include "gfx_soft.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace Miyoo {
// ---------------------------------------------------------------------------------------------------------------------
// The parts of the MI API that are needed here

struct GfxRect {
    int32_t x, y;
    uint32_t w, h;
};
struct GfxSurface {
    uint64_t phys;
    int32_t format;
    uint32_t w, h, stride;
};
struct GfxColorKey {
    uint8_t enable;
    int32_t op, format;
    uint32_t start, end;
};
struct GfxOpt {
    GfxRect clip;
    GfxColorKey srcKey, dstKey;
    int32_t srcBlend, dstBlend, mirror, rotate, blendFlags;
    uint32_t srcConst, dstConst;
};
enum { FMT_RGB565 = 6, FMT_ARGB8888 = 11, ROTATE_180 = 2, BLEND_ONE = 1 };

struct AoAttr {
    int32_t rate, bits, mode, sound;
    uint32_t frames, samplesPerFrame, codecChannels, channels;
    struct {
        int32_t format, mclk;
        uint8_t syncClock;
    } i2s;
};
struct AoFrame {
    int32_t bits, sound;
    void* data[16];
    uint64_t timestamp;
    uint32_t seq, len, pool[2];
    void* src[16];
    uint32_t srcLen;
};

static int (*SysInit)();
static int (*SysMmaAlloc)(uint8_t*, uint32_t, uint64_t*);
static int (*SysMmaFree)(uint64_t);
static int (*SysMmap)(uint64_t, uint32_t, void**, uint8_t);
static int (*SysMunmap)(void*, uint32_t);
static int (*SysFlush)(void*, uint32_t);
static int (*GfxOpen)();
static int (*GfxClose)();
static int (*GfxWait)(uint8_t, uint16_t);
static int (*GfxFill)(GfxSurface*, GfxRect*, uint32_t, uint16_t*);
static int (*GfxBlit)(GfxSurface*, GfxRect*, GfxSurface*, GfxRect*, GfxOpt*, uint16_t*);
static int (*AoSetPubAttr)(int, AoAttr*);
static int (*AoEnable)(int);
static int (*AoDisable)(int);
static int (*AoEnableChn)(int, int);
static int (*AoDisableChn)(int, int);
static int (*AoClear)(int, int);
static int (*AoSend)(int, int, AoFrame*, int);

static_assert(BTN_A == 0x8000 && BTN_B == 0x4000 && BTN_Z == 0x2000 && BTN_START == 0x1000);
static_assert(sizeof(input_event) == 16 && sizeof(GfxSurface) == 24);

static void* OpenLib(const char* name) {
    void* h = dlopen(name, RTLD_NOW | RTLD_GLOBAL);
    if (!h) {
        h = dlopen((std::string("/config/lib/") + name).c_str(), RTLD_NOW | RTLD_GLOBAL);
    }
    if (!h) {
        fprintf(stderr, "[miyoo] %s\n", dlerror());
    }
    return h;
}

template <typename T> static bool Sym(void* lib, T& fn, const char* name) {
    fn = lib ? (T)dlsym(lib, name) : nullptr;
    if (!fn) {
        fprintf(stderr, "[miyoo] missing %s\n", name);
    }
    return fn != nullptr;
}

static bool InitSys() {
    static int state = 0;
    if (state == 0) {
        OpenLib("libmi_common.so");
        void* sys = OpenLib("libmi_sys.so");
        const bool ok = Sym(sys, SysInit, "MI_SYS_Init") & Sym(sys, SysMmaAlloc, "MI_SYS_MMA_Alloc") &
                        Sym(sys, SysMmaFree, "MI_SYS_MMA_Free") & Sym(sys, SysMmap, "MI_SYS_Mmap") &
                        Sym(sys, SysMunmap, "MI_SYS_Munmap") & Sym(sys, SysFlush, "MI_SYS_FlushInvCache");
        state = ok && SysInit() == 0 ? 1 : -1;
    }
    return state == 1;
}

// ---------------------------------------------------------------------------------------------------------------------
// Display

static int sFb = -1;
static fb_var_screeninfo sVar;
static fb_fix_screeninfo sFix;
static uint64_t sPhys[2];
static void* sVirt[2];
static uint32_t sBufSize;
static int sPage = 0;

static GfxSurface FbSurface(int page) {
    return { sFix.smem_start + (uint64_t)page * sVar.yres * sFix.line_length, FMT_ARGB8888, sVar.xres, sVar.yres,
             sFix.line_length };
}

static void ShowPage(int page) {
    sVar.yoffset = page * sVar.yres;
    ioctl(sFb, FBIOPAN_DISPLAY, &sVar);
}

// Panning waits for the vertical blank. A thread of its own does that, so that the renderer can go on.
static std::thread sFlipThread;
static std::mutex sFlipMutex;
static std::condition_variable sFlipCv;
static int sFlipPage = -1; // page waiting to be shown
static bool sFlipQuit = false;

static void FlipMain() {
    std::unique_lock<std::mutex> lk(sFlipMutex);
    for (;;) {
        sFlipCv.wait(lk, [] { return sFlipQuit || sFlipPage >= 0; });
        if (sFlipPage < 0) {
            return;
        }
        const int page = sFlipPage;
        lk.unlock();
        ShowPage(page);
        lk.lock();
        sFlipPage = -1;
        sFlipCv.notify_all();
    }
}

static void Present(const uint16_t* px, int w, int h, int stride) {
    const int i = px == sVirt[0] ? 0 : 1;
    SysFlush(sVirt[i], sBufSize);
    GfxSurface src = { sPhys[i], FMT_RGB565, (uint32_t)w, (uint32_t)h, (uint32_t)stride * 2 };
    GfxRect srcRect = { 0, 0, (uint32_t)w, (uint32_t)h };
    const int page = sPage ^ 1;
    {
        std::unique_lock<std::mutex> lk(sFlipMutex);
        sFlipCv.wait(lk, [] { return sFlipPage < 0; });
    }
    GfxSurface dst = FbSurface(page);
    GfxRect dstRect = { 0, 0, sVar.xres, sVar.yres };
    GfxOpt opt{};
    opt.clip = dstRect;
    opt.srcBlend = BLEND_ONE;
    opt.rotate = ROTATE_180; // the panel is mounted upside down
    uint16_t fence = 0;
    const int r = GfxBlit(&src, &srcRect, &dst, &dstRect, &opt, &fence);
    GfxWait(0, fence);
    static bool reported = false;
    if (r != 0 && !reported) {
        reported = true;
        fprintf(stderr, "[miyoo] blit failed: %08x\n", r);
    }
    {
        std::lock_guard<std::mutex> lk(sFlipMutex);
        sFlipPage = page;
    }
    sFlipCv.notify_all();
    sPage = page;
}

static void ClearPages() {
    for (int p = 0; p < 2; p++) {
        GfxSurface dst = FbSurface(p);
        GfxRect rect = { 0, 0, sVar.xres, sVar.yres };
        uint16_t fence = 0;
        GfxFill(&dst, &rect, 0xFF000000, &fence);
        GfxWait(0, fence);
    }
}

static bool ReadMode() {
    return sFb >= 0 && ioctl(sFb, FBIOGET_VSCREENINFO, &sVar) == 0 && ioctl(sFb, FBIOGET_FSCREENINFO, &sFix) == 0;
}

static bool HasTwoPages() { return sVar.yres_virtual >= sVar.yres * 2 && sVar.bits_per_pixel == 32; }

// Onion keeps two pages of 32 bits, but another program may have left a different mode behind, for example after a crash
static bool SetTwoPages() {
    sVar.yres_virtual = sVar.yres * 2;
    sVar.yoffset = 0;
    sVar.bits_per_pixel = 32;
    sVar.red = { 16, 8, 0 };
    sVar.green = { 8, 8, 0 };
    sVar.blue = { 0, 8, 0 };
    sVar.transp = { 24, 8, 0 };
    sVar.activate = FB_ACTIVATE_NOW;
    return ioctl(sFb, FBIOPUT_VSCREENINFO, &sVar) == 0 && ReadMode() && HasTwoPages();
}

bool DisplayInit(int width, int height) {
    if (!InitSys()) {
        return false;
    }
    void* gfx = OpenLib("libmi_gfx.so");
    if (!(Sym(gfx, GfxOpen, "MI_GFX_Open") & Sym(gfx, GfxClose, "MI_GFX_Close") & Sym(gfx, GfxWait, "MI_GFX_WaitAllDone") &
          Sym(gfx, GfxFill, "MI_GFX_QuickFill") & Sym(gfx, GfxBlit, "MI_GFX_BitBlit")) ||
        GfxOpen() != 0) {
        return false;
    }
    sFb = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    if (!ReadMode() || (!HasTwoPages() && !SetTwoPages())) {
        fprintf(stderr, "[miyoo] unexpected framebuffer: %ux%u, %u rows in memory, %u bits\n", sVar.xres, sVar.yres,
                sVar.yres_virtual, sVar.bits_per_pixel);
        return false;
    }
    const int stride = (width + Fast::Soft::kStridePad + 15) & ~15;
    sBufSize = (stride * height * 2 + 32 + 4095) & ~4095u;
    for (int i = 0; i < 2; i++) {
        if (SysMmaAlloc(nullptr, sBufSize, &sPhys[i]) != 0 || SysMmap(sPhys[i], sBufSize, &sVirt[i], 1) != 0) {
            fprintf(stderr, "[miyoo] no memory for the screen\n");
            return false;
        }
    }
    ClearPages();
    Fast::Soft::SetColorBuffers((uint16_t*)sVirt[0], (uint16_t*)sVirt[1]);
    sFlipThread = std::thread(FlipMain);
    Fast::Soft::SetPresentCallback(Present);
    return true;
}

void DisplayExit() {
    if (sFb < 0) {
        return;
    }
    Fast::Soft::SetPresentCallback(nullptr);
    {
        std::lock_guard<std::mutex> lk(sFlipMutex);
        sFlipQuit = true;
    }
    sFlipCv.notify_all();
    sFlipThread.join();
    ClearPages();
    ShowPage(0);
    close(sFb);
    sFb = -1;
    // The renderer may still hold the color buffers; the driver releases them together with the process
}

// ---------------------------------------------------------------------------------------------------------------------
// Buttons

static int sInput = -1;
static bool sKeys[256];
static bool sMenuAlone = false;
static std::atomic<bool> sQuit{ false };

bool QuitRequested() { return sQuit; }
void RequestQuit() { sQuit = true; }

void InputInit() {
    sInput = open("/dev/input/event0", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
}

static float Ramp(float v, float target) {
    // About five logic frames to full deflection, faster on the way back
    const float step = target == 0 || v * target < 0 ? 32.0f : 17.0f;
    return v < target ? std::min(v + step, target) : std::max(v - step, target);
}

void WritePad(OSContPad* pad) {
    input_event ev;
    while (sInput >= 0 && read(sInput, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
        if (ev.type != EV_KEY || ev.code >= 256 || ev.value > 1) {
            continue;
        }
        sKeys[ev.code] = ev.value;
        if (ev.code == KEY_ESC) {
            // Menu together with other buttons is used by the system (brightness etc.)
            if (ev.value) {
                sMenuAlone = true;
            } else if (sMenuAlone) {
                sQuit = true;
            }
        } else {
            sMenuAlone = false;
        }
    }
    static const struct {
        uint8_t key;
        uint16_t button;
    } kMap[] = {
        { KEY_SPACE, BTN_A },       // A: laser
        { KEY_LEFTCTRL, BTN_B },    // B: bomb
        { KEY_LEFTSHIFT, BTN_CUP }, // X: change view
        { KEY_LEFTALT, BTN_CRIGHT }, // Y: answer radio
        { KEY_E, BTN_Z },           // L1: bank left
        { KEY_T, BTN_R },           // R1: bank right
        { KEY_TAB, BTN_CDOWN },     // L2: brake
        { KEY_BACKSPACE, BTN_CLEFT }, // R2: boost
        { KEY_ENTER, BTN_START },
        { KEY_RIGHTCTRL, BTN_L }, // Select
    };
    for (const auto& m : kMap) {
        if (sKeys[m.key]) {
            pad->button |= m.button;
        }
    }
    static float x = 0, y = 0;
    const int dx = sKeys[KEY_RIGHT] - sKeys[KEY_LEFT], dy = sKeys[KEY_UP] - sKeys[KEY_DOWN];
    const float full = dx && dy ? 66.0f : 80.0f;
    x = Ramp(x, dx * full);
    y = Ramp(y, dy * full);
    if (x != 0 || y != 0) {
        pad->stick_x = (int8_t)x;
        pad->stick_y = (int8_t)y;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Sound

static AudioPlayer* sPlayer = nullptr;
static constexpr int kAoChunk = 512, kAoFrames = 4;

// There is no other sound backend to fall back to, so on failure the game simply runs without sound
bool AudioPlayer::DoInit() {
    if (getenv("SOFT_NOSOUND") || !InitSys()) {
        return true;
    }
    void* ao = OpenLib("libmi_ao.so");
    if (!(Sym(ao, AoSetPubAttr, "MI_AO_SetPubAttr") & Sym(ao, AoEnable, "MI_AO_Enable") &
          Sym(ao, AoDisable, "MI_AO_Disable") & Sym(ao, AoEnableChn, "MI_AO_EnableChn") &
          Sym(ao, AoDisableChn, "MI_AO_DisableChn") & Sym(ao, AoClear, "MI_AO_ClearChnBuf") &
          Sym(ao, AoSend, "MI_AO_SendFrame"))) {
        return true;
    }
    AoAttr attr{};
    attr.rate = GetSampleRate();
    attr.sound = 1; // stereo, 16 bit, I2S master
    attr.frames = kAoFrames;
    attr.samplesPerFrame = kAoChunk;
    attr.channels = 2;
    int r;
    if ((r = AoSetPubAttr(0, &attr)) != 0 || (r = AoEnable(0)) != 0 || (r = AoEnableChn(0, 0)) != 0) {
        fprintf(stderr, "[miyoo] cannot open sound output: %08x\n", r);
        return true;
    }
    mRing.resize(kRing * 2);
    sPlayer = this;
    mThread = std::thread(&AudioPlayer::ThreadMain, this);
    return true;
}

void AudioExit() {
    if (sPlayer) {
        sPlayer->Stop();
    }
}

AudioPlayer::~AudioPlayer() {
    Stop();
    sPlayer = nullptr;
}

void AudioPlayer::Stop() {
    if (mThread.joinable()) {
        {
            std::lock_guard<std::mutex> lk(mMutex);
            mQuit = true;
        }
        mCv.notify_all();
        mThread.join();
        AoClear(0, 0);
        AoDisableChn(0, 0);
        AoDisable(0);
    }
}

void AudioPlayer::ThreadMain() {
    int16_t chunk[kAoChunk * 2];
    for (;;) {
        {
            std::unique_lock<std::mutex> lk(mMutex);
            mCv.wait(lk, [&] { return mQuit || mWrite - mRead >= (size_t)kAoChunk; });
            if (mQuit) {
                return;
            }
            for (int i = 0; i < kAoChunk; i++) {
                const size_t p = (mRead + i) & (kRing - 1);
                chunk[i * 2] = mRing[p * 2];
                chunk[i * 2 + 1] = mRing[p * 2 + 1];
            }
            mRead += kAoChunk;
        }
        AoFrame f{};
        f.sound = 1;
        f.data[0] = chunk;
        f.len = sizeof(chunk);
        const int r = AoSend(0, 0, &f, 500); // blocks while the queue of the driver is full
        static bool reported = false;
        if (r != 0 && !reported) {
            reported = true;
            fprintf(stderr, "[miyoo] sound output failed: %08x\n", r);
        }
    }
}

int32_t AudioPlayer::Buffered() {
    std::lock_guard<std::mutex> lk(mMutex);
    return mWrite - mRead;
}

void AudioPlayer::Play(const uint8_t* buf, size_t len) {
    const size_t n = len / 4;
    const int16_t* s = (const int16_t*)buf;
    {
        std::lock_guard<std::mutex> lk(mMutex);
        if (mRing.empty() || mWrite - mRead > 6000) {
            return;
        }
        for (size_t i = 0; i < n; i++) {
            const size_t p = (mWrite + i) & (kRing - 1);
            mRing[p * 2] = s[i * 2];
            mRing[p * 2 + 1] = s[i * 2 + 1];
        }
        mWrite += n;
    }
    mCv.notify_one();
}
} // namespace Miyoo
#endif
