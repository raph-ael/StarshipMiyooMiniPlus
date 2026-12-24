#include "MessageLookupFactory.h"
#include "../type/Message.h"
#include "spdlog/spdlog.h"
#include "resourcebridge.h"
#include "ResourceUtil.h"

namespace SF64 {
std::shared_ptr<Ship::IResource> ResourceFactoryBinaryMessageLookupV0::ReadResource(std::shared_ptr<Ship::File> file,
                                                                                    std::shared_ptr<Ship::ResourceInitData> initData) {
    if (!FileHasValidFormatAndReader(file, initData)) {
        return nullptr;
    }

    auto table = std::make_shared<MessageLookup>(initData);
    auto reader = std::get<std::shared_ptr<Ship::BinaryReader>>(file->Reader);
    auto count = reader->ReadUInt32();

    for (uint32_t i = 0; i < count - 1; i++) {
        auto id = reader->ReadInt32();
        auto crc = reader->ReadUInt64();

        const char* name = ResourceGetNameByCrc(crc);
        if (name == nullptr) {
            continue;
        }
        // Translated messages are stored as de/ast_radio/..., the game knows them as ast_radio/...
        // Load them by that name, so that there is one copy and pointers can be compared.
        if (const char* plain = strstr(name, "ast_radio/"); plain != nullptr) {
            name = plain;
        }
        // Not LoadResource: that waits for a loader thread, and on a device with two cores this is the only one
        auto message = Ship::Context::GetInstance()->GetResourceManager()->LoadResourceProcess(name);
        table->mLookupTable.push_back(
            { id, message ? static_cast<uint16_t*>(message->GetRawPointer()) : nullptr, strdup(name) });
    }
    // The game searches up to this entry
    table->mLookupTable.push_back({ -1, nullptr, "" });

    return table;
}
} // namespace LUS
