#include "Language.h"
#include "Engine.h"

#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <unordered_map>

#include "Context.h"
#include "resource/ResourceManager.h"
#include "resource/archive/ArchiveManager.h"
#include "resource/archive/Archive.h"
#include "resource/type/Texture.h"
#include "public/bridge/consolevariablebridge.h"
#include "public/bridge/resourcebridge.h"

static Language sLanguage = LANGUAGE_ENGLISH;
static bool sEuropean = false;

static std::shared_ptr<Ship::ArchiveManager> Archives() {
    return Ship::Context::GetInstance()->GetResourceManager()->GetArchiveManager();
}

extern "C" void Language_Init(void) {
    const auto archives = Archives()->GetArchives();
    sEuropean = !archives->empty() && archives->front()->GetGameVersion() == SF64_VER_EU;

    const char* language = getenv("SF64_LANGUAGE");
    if (sEuropean && language != nullptr) {
        const char* folder = strcasecmp(language, "de") == 0 ? "de" : strcasecmp(language, "fr") == 0 ? "fr" : "";
        if (folder[0] != 0 && Archives()->SetVariant(folder) > 0) {
            sLanguage = folder[0] == 'd' ? LANGUAGE_GERMAN : LANGUAGE_FRENCH;
        }
    }
    if (const char* voices = getenv("SF64_VOICES"); voices != nullptr && GameEngine::HasVersion(SF64_VER_EU)) {
        CVarSetInteger("gVoiceLanguage", strcasecmp(voices, "lylat") == 0);
    }
}

extern "C" Language Language_Get(void) {
    return sLanguage;
}

extern "C" int Language_IsEuropean(void) {
    return sEuropean;
}

extern "C" void Language_FitTexture(const void* texture, unsigned int* width, unsigned int* height, float* xPos,
                                    float* yPos, float xScale, float yScale) {
    struct Size {
        unsigned int width, height;
    };
    static std::unordered_map<const void*, Size> sSizes; // 0: not translated

    if (sLanguage == LANGUAGE_ENGLISH || !GameEngine_OTRSigCheck(static_cast<const char*>(texture))) {
        return;
    }
    auto found = sSizes.find(texture);
    if (found == sSizes.end()) {
        const char* path = static_cast<const char*>(texture) + strlen("__OTR__");
        Size size = { 0, 0 };
        if (Archives()->HasVariant(path)) {
            const auto resource = std::dynamic_pointer_cast<Fast::Texture>(
                Ship::Context::GetInstance()->GetResourceManager()->LoadResource(path));
            if (resource != nullptr) {
                size = { resource->Width, resource->Height };
            }
        }
        found = sSizes.emplace(texture, size).first;
    }
    const Size& size = found->second;
    if (size.width == 0 || (size.width == *width && size.height == *height)) {
        return;
    }
    *xPos += (static_cast<float>(*width) - static_cast<float>(size.width)) * xScale / 2.0f;
    *yPos += (static_cast<float>(*height) - static_cast<float>(size.height)) * yScale / 2.0f;
    *width = size.width;
    *height = size.height;
}
