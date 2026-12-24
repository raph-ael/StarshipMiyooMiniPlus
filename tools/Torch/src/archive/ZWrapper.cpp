#include "ZWrapper.h"
#include <filesystem>
#include <iostream>
#include <fstream>

#include "spdlog/spdlog.h"
#include <Companion.h>
#include <miniz/zip_file.hpp>

namespace fs = std::filesystem;

ZWrapper::ZWrapper(const std::string& path) {
    this->mPath = path;
    this->mZip = std::shared_ptr<void>(new mz_zip_archive(), [](void* zip) { delete (mz_zip_archive*) zip; });
}

int32_t ZWrapper::CreateArchive() {
    if(!mz_zip_writer_init_file((mz_zip_archive*) this->mZip.get(), mPath.c_str(), 0)){
        throw std::runtime_error("Cannot write " + mPath);
    }
    SPDLOG_INFO("Loaded ZIP (O2R) archive: {}", mPath.c_str());
    return 0;
}

bool ZWrapper::AddFile(const std::string& path, std::vector<char> data) {
    char* fileData = data.data();
    size_t fileSize = data.size();

    if(Companion::Instance != nullptr && Companion::Instance->IsDebug()){
        SPDLOG_INFO("Creating debug file: debug/{}", path);
        std::string dpath = "debug/" + path;
        if(!fs::exists(fs::path(dpath).parent_path())){
            fs::create_directories(fs::path(dpath).parent_path());
        }
        std::ofstream stream(dpath, std::ios::binary);
        stream.write(fileData, fileSize);
        stream.close();
    }

#ifdef __arm__
    const int level = 3; // handhelds are slow, and most of the data does not get smaller
#else
    const int level = MZ_BEST_COMPRESSION;
#endif
    if(!mz_zip_writer_add_mem((mz_zip_archive*) this->mZip.get(), path.c_str(), fileData, fileSize, level)){
        throw std::runtime_error("Cannot write to " + mPath);
    }
    return true;
}

int32_t ZWrapper::Close(void) {
    auto zip = (mz_zip_archive*) this->mZip.get();
    if(!mz_zip_writer_finalize_archive(zip) || !mz_zip_writer_end(zip)){
        throw std::runtime_error("Cannot finish " + mPath);
    }
    return 0;
}
