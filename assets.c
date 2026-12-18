#include "assets.h"

#include "assets_embedded.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(PLATFORM_WEB)
    #define ASSET_DISK_FALLBACK 1
#else
    #define ASSET_DISK_FALLBACK 0
#endif

static int AssetCompare(const void *key, const void *element)
{
    const char *path = (const char *)key;
    const EmbeddedAsset *asset = (const EmbeddedAsset *)element;
    return strcmp(path, asset->path);
}

static const EmbeddedAsset *AssetFind(const char *path)
{
    if ((path == NULL) || (embedded_assets_count == 0)) return NULL;
    return (const EmbeddedAsset *)bsearch(path, embedded_assets, embedded_assets_count,
                                          sizeof(embedded_assets[0]), AssetCompare);
}

#if ASSET_DISK_FALLBACK
static unsigned char *AssetLoadDisk(const char *path, int *size)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL) return NULL;

    if (fseek(file, 0, SEEK_END) != 0)
    {
        fclose(file);
        return NULL;
    }

    long length = ftell(file);
    if (length <= 0)
    {
        fclose(file);
        return NULL;
    }

    if (fseek(file, 0, SEEK_SET) != 0)
    {
        fclose(file);
        return NULL;
    }

    unsigned char *data = (unsigned char *)MemAlloc((unsigned int)length);
    if (data == NULL)
    {
        fclose(file);
        return NULL;
    }

    size_t read = fread(data, 1, (size_t)length, file);
    fclose(file);

    if (read != (size_t)length)
    {
        MemFree(data);
        return NULL;
    }

    *size = (int)read;
    return data;
}
#endif

static unsigned char *AssetLoadFileData(const char *fileName, int *dataSize)
{
    if (dataSize != NULL) *dataSize = 0;
    if (fileName == NULL) return NULL;

    const EmbeddedAsset *asset = AssetFind(fileName);
    if (asset != NULL)
    {
        unsigned char *copy = (unsigned char *)MemAlloc(asset->size);
        if (copy == NULL) return NULL;

        memcpy(copy, asset->data, asset->size);
        if (dataSize != NULL) *dataSize = (int)asset->size;
        return copy;
    }

#if ASSET_DISK_FALLBACK
    return AssetLoadDisk(fileName, dataSize);
#else
    return NULL;
#endif
}

bool AssetExists(const char *path)
{
    if (AssetFind(path) != NULL) return true;

#if ASSET_DISK_FALLBACK
    return FileExists(path);
#else
    (void)path;
    return false;
#endif
}

void AssetsInit(void)
{
    SetLoadFileDataCallback(AssetLoadFileData);
}
