#ifndef SOH_MOD_API_USER_FILES_H
#define SOH_MOD_API_USER_FILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t structSize;
    uint8_t* data;
    uint64_t size;
    char name[256];
} SOHUserFile;

#define SOH_USER_FILE_MIN_SIZE (offsetof(SOHUserFile, name) + sizeof(((SOHUserFile*)0)->name))

// A picked file the mod reads in ranges instead of whole, for files too large to copy into memory (disc images).
typedef struct {
    uint32_t structSize;
    uint64_t size;
    char name[256];
    void* handle;
} SOHUserFileStream;

#define SOH_USER_FILE_STREAM_MIN_SIZE (offsetof(SOHUserFileStream, handle) + sizeof(((SOHUserFileStream*)0)->handle))

bool UserFiles_Pick(const char* title, const char* filterName, const char* filterPatterns, SOHUserFile* file);
void UserFiles_Free(SOHUserFile* file);
bool UserFiles_Open(const char* title, const char* filterName, const char* filterPatterns, SOHUserFileStream* file);
bool UserFiles_Read(SOHUserFileStream* file, uint64_t offset, void* buffer, uint64_t size);
void UserFiles_Close(SOHUserFileStream* file);
bool UserFiles_SaveToMods(const char* fileName, const void* data, uint64_t size);
uint32_t UserFiles_ReadMods(const char* extensions,
                            bool (*visit)(const char* path, const uint8_t* data, uint64_t size, void* userData),
                            void* userData);
bool UserFiles_MountArchive(const char* title);
bool UserFiles_HasModArchiveFile(const char* fileName);

#ifdef __cplusplus
}

#include <filesystem>

void UserFiles_ApplyPending(const std::filesystem::path& modsDirectory);
#endif

#endif
