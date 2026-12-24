#pragma once
#ifdef USE_SOFTRAST
#include "gfx_rendering_api.h"
#include "../interpreter.h"
#include <atomic>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// Tiled, multithreaded software renderer for devices without a GPU.
// The main thread clips and sets up triangles; bands of scanlines are rasterized by a worker thread
// (helped by the main thread whenever it would otherwise have to wait).

namespace Fast {
namespace Soft {
constexpr int kStridePad = 16; // blocks of 8 pixels may touch pixels beyond the right edge
constexpr int kBandHeight = 16;
constexpr int kMaxInputs = 7;

struct TexData {
    uint32_t* texels = nullptr;
    int w = 0, h = 0;
};

struct Tex {
    TexData data;
    uint8_t cms = 0, cmt = 0;
    bool live = false;
};

struct Frame;
struct Stats {
    uint64_t setupNs = 0, rasterNs = 0, waitNs = 0, tris = 0, frames = 0;
};
// Called from the thread that finished the frame.
using PresentFn = void (*)(const uint16_t* pixels, int width, int height, int stride);
void SetPresentCallback(PresentFn fn);
// Optionally provide the color buffers (e.g. physically contiguous memory). Must outlive the renderer.
void SetColorBuffers(uint16_t* a, uint16_t* b);
Stats TakeStats();
void WaitIdle();
} // namespace Soft

class GfxRenderingAPISoft final : public GfxRenderingAPI {
  public:
    GfxRenderingAPISoft();
    ~GfxRenderingAPISoft() override;
    const char* GetName() override;
    int GetMaxTextureSize() override;
    GfxClipParameters GetClipParameters() override;
    void UnloadShader(ShaderProgram* oldPrg) override;
    void LoadShader(ShaderProgram* newPrg) override;
    ShaderProgram* CreateAndLoadNewShader(uint64_t shaderId0, uint32_t shaderId1) override;
    ShaderProgram* LookupShader(uint64_t shaderId0, uint32_t shaderId1) override;
    void ShaderGetInfo(ShaderProgram* prg, uint8_t* numInputs, bool usedTextures[2]) override;
    uint32_t NewTexture() override;
    void SelectTexture(int tile, uint32_t textureId) override;
    void UploadTexture(const uint8_t* rgba32Buf, uint32_t width, uint32_t height) override;
    void SetSamplerParameters(int sampler, bool linear_filter, uint32_t cms, uint32_t cmt) override;
    void SetDepthTestAndMask(bool depth_test, bool z_upd) override;
    void SetZmodeDecal(bool decal) override;
    void SetViewport(int x, int y, int width, int height) override;
    void SetScissor(int x, int y, int width, int height) override;
    void SetUseAlpha(bool useAlpha) override;
    void DrawTriangles(float buf_vbo[], size_t buf_vbo_len, size_t buf_vbo_num_tris) override;
    void Init() override;
    void OnResize() override;
    void StartFrame() override;
    void EndFrame() override;
    void FinishRender() override;
    int CreateFramebuffer() override;
    void UpdateFramebufferParameters(int fb_id, uint32_t width, uint32_t height, uint32_t msaa_level,
                                     bool opengl_invertY, bool render_target, bool has_depth_buffer,
                                     bool can_extract_depth) override;
    void StartDrawToFramebuffer(int fbId, float noiseScale) override;
    void CopyFramebuffer(int fbDstId, int fbSrcId, int srcX0, int srcY0, int srcX1, int srcY1, int dstX0, int dstY0,
                         int dstX1, int dstY1) override;
    void ClearFramebuffer(bool color, bool depth) override;
    void ReadFramebufferToCPU(int fbId, uint32_t width, uint32_t height, uint16_t* rgba16Buf) override;
    void ResolveMSAAColorBuffer(int fbIdTarger, int fbIdSrc) override;
    std::unordered_map<std::pair<float, float>, uint16_t, hash_pair_ff>
    GetPixelDepth(int fb_id, const std::set<std::pair<float, float>>& coordinates) override;
    void* GetFramebufferTextureId(int fbId) override;
    void SelectTextureFb(int fbId) override;
    void DeleteTexture(uint32_t texId) override;
    void SetTextureFilter(FilteringMode mode) override;
    FilteringMode GetTextureFilter() override;
    void SetSrgbMode() override;
    ImTextureID GetTextureById(int id) override;

    void HelpUntilDone();

  private:
    void Resize(int w, int h);
    uint32_t CurrentState();
    void EmitTriangle(const float* a, const float* b, const float* c, uint32_t state);
    void WorkerMain();

    std::map<std::pair<uint64_t, uint32_t>, std::unique_ptr<ShaderProgram>> mShaders;
    ShaderProgram* mShader = nullptr;
    std::vector<Soft::Tex> mTextures;
    uint32_t mSelected[SHADER_MAX_TEXTURES] = {};
    int mActiveTile = 0;
    int mWidth = 0, mHeight = 0;
    float mVpX = 0, mVpY = 0, mVpW = 0, mVpH = 0;
    int mSc[4] = {};
    bool mUseAlpha = false;
    int mNumFb = 1, mCurFb = 0;
    FilteringMode mFilter = FILTER_NONE;

    std::unique_ptr<Soft::Frame> mFrames[2];
    int mBuild = 0;
    std::thread mWorker;
    std::mutex mMutex;
    std::condition_variable mCvWork, mCvDone;
    Soft::Frame* mPending = nullptr; // guarded by mMutex
    bool mQuit = false;
};
} // namespace Fast
#endif
