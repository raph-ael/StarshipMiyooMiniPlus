#include "MemoryStream.h"
#include <cstring>

#ifndef _MSC_VER
#define memcpy_s(dest, destSize, source, sourceSize) memcpy(dest, source, destSize)
#endif

LUS::MemoryStream::MemoryStream() {
    mBuffer = std::vector<char>();
    // mBuffer.reserve(1024 * 16);
    mBufferSize = 0;
    mBaseAddress = 0;
}

LUS::MemoryStream::MemoryStream(char* nBuffer, size_t nBufferSize) : MemoryStream() {
    mView = nBuffer;
    mBufferSize = nBufferSize;
    mBaseAddress = 0;
}

LUS::MemoryStream::~MemoryStream() {
}

void LUS::MemoryStream::Own() {
    if (mView) {
        mBuffer.assign(mView, mView + mBufferSize);
        mView = nullptr;
    }
}

uint64_t LUS::MemoryStream::GetLength() {
    return mView ? mBufferSize : mBuffer.size();
}

void LUS::MemoryStream::Seek(int32_t offset, SeekOffsetType seekType) {
    if (seekType == SeekOffsetType::Start) {
        mBaseAddress = offset;
    } else if (seekType == SeekOffsetType::Current) {
        mBaseAddress += offset;
    } else if (seekType == SeekOffsetType::End) {
        mBaseAddress = mBufferSize - 1 - offset;
    }
}

std::unique_ptr<char[]> LUS::MemoryStream::Read(size_t length) {
    std::unique_ptr<char[]> result = std::make_unique<char[]>(length);

    memcpy_s(result.get(), length, Data() + mBaseAddress, length);
    mBaseAddress += length;

    return result;
}

void LUS::MemoryStream::Read(const char* dest, size_t length) {
    memcpy_s((void*)dest, length, Data() + mBaseAddress, length);
    mBaseAddress += length;
}

int8_t LUS::MemoryStream::ReadByte() {
    return Data()[mBaseAddress++];
}

void LUS::MemoryStream::Write(char* srcBuffer, size_t length) {
    Own();
    if (mBaseAddress + length >= mBuffer.size()) {
        mBuffer.resize(mBaseAddress + length);
        mBufferSize += length;
    }

    memcpy_s(&mBuffer[mBaseAddress], length, srcBuffer, length);
    mBaseAddress += length;
}

void LUS::MemoryStream::WriteByte(int8_t value) {
    Own();
    if (mBaseAddress >= mBuffer.size()) {
        mBuffer.resize(mBaseAddress + 1);
        mBufferSize = mBaseAddress;
    }

    mBuffer[mBaseAddress++] = value;
}

std::vector<char> LUS::MemoryStream::ToVector() {
    Own();
    return mBuffer;
}

void LUS::MemoryStream::Flush() {
}

void LUS::MemoryStream::Close() {
}
