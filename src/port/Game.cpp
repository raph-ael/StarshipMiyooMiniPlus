#include <libultraship.h>

#include <Fast3D/interpreter.h>
#include "Engine.h"
#ifdef USE_SOFTRAST
#include <Fast3D/backends/gfx_soft_window.h>
#include <unistd.h>
#endif

extern "C" {
#include <sf64mesg.h>
    void Main_SetVIMode(void);
    void Main_Initialize(void);
    void Main_ThreadEntry(void* arg);
    void Lib_FillScreen(u8 setFill);
    void Graphics_ThreadUpdate();
    void AudioThread_CreateTask();
}

extern "C"
void Graphics_PushFrame(Gfx* data) {
    GameEngine::ProcessGfxCommands(data);
}

extern "C" void Timer_Update();

#ifdef MIYOO
#include <signal.h>
#include <Fast3D/backends/gfx_soft_miyoo.h>
#include <ucontext.h>
#include <unistd.h>
extern "C" char __executable_start, etext;

// Prints registers and everything on the stack that looks like a return address; resolve with nm.
static void MiyooCrash(int sig, siginfo_t* info, void* data) {
    const auto& m = ((ucontext_t*) data)->uc_mcontext;
    fprintf(stderr, "[crash] signal %d addr %p pc %08lx lr %08lx\n[crash] r0 %08lx r1 %08lx r2 %08lx r3 %08lx r4 %08lx r5 %08lx\n[crash] stack",
            sig, info->si_addr, m.arm_pc, m.arm_lr, m.arm_r0, m.arm_r1, m.arm_r2, m.arm_r3, m.arm_r4, m.arm_r5);
    const uintptr_t* sp = (const uintptr_t*) m.arm_sp;
    for (int i = 0, n = 0; i < 600 && n < 24; i++) {
        if (sp[i] >= (uintptr_t) &__executable_start && sp[i] < (uintptr_t) &etext) {
            fprintf(stderr, " %08lx", (unsigned long) sp[i]);
            n++;
        }
    }
    fprintf(stderr, "\n");
    _exit(128 + sig);
}

static void InstallCrashHandler() {
    signal(SIGTERM, [](int) { Miyoo::RequestQuit(); });
    signal(SIGINT, [](int) { Miyoo::RequestQuit(); });
    struct sigaction sa = {};
    sa.sa_sigaction = MiyooCrash;
    sa.sa_flags = SA_SIGINFO;
    for (int sig : { SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE }) {
        sigaction(sig, &sa, nullptr);
    }
}
#endif

void push_frame() {
    Graphics_ThreadUpdate();
    GameEngine::StartAudioFrame();
    GameEngine::Instance->StartFrame();
    Timer_Update();
    // thread5_iteration();
    GameEngine::EndAudioFrame();
}

#ifdef _WIN32
int SDL_main(int argc, char **argv) {
#else
#if defined(__cplusplus) && defined(PLATFORM_IOS)
extern "C"
#endif
int main(int argc, char *argv[]) {
#endif
    GameEngine::Create();
#ifdef MIYOO
    InstallCrashHandler();
#endif
    Main_SetVIMode();
    Lib_FillScreen(1);
    Main_Initialize();
    Main_ThreadEntry(NULL);
    while (WindowIsRunning()) {
        push_frame();
    }
    GameEngine::Instance->Destroy();
#ifdef USE_SOFTRAST
    // Everything is saved. Skip the static destructors, they would run while helper threads are still active.
    Fast::SoftShutdown();
    fflush(nullptr);
    _exit(0);
#endif
    return 0;
}