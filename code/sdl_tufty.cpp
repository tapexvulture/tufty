#include <assert.h>
#include <stdarg.h>

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_filesystem.h>

#include "tufty_platform.h"

static bool GlobalRunning;

static const int FramebufWidth = 1920;
static const int FramebufHeight = 1080;
static const int FramebufBytesPerPixel = 4;

// Platform services the game calls through game_memory
DEBUG_OUTPUT(DebugOutput)
{
    char Printbuf[512];
    int PrintbufSize = sizeof(Printbuf);

    va_list Args;
    va_start(Args, pFormat);
    int Len = SDL_vsnprintf(Printbuf, PrintbufSize, pFormat, Args);
    va_end(Args);

    if (Len >= PrintbufSize) {
        SDL_Log("Error: DebugOutput message didn't fit; truncated:");
    }
    SDL_Log("%s", Printbuf);
}

DEBUG_PLATFORM_GET_FILE_SIZE(DEBUGPlatformGetFileSize)
{
    u32 Result = 0;

    SDL_PathInfo Info;
    b32 Found = SDL_GetPathInfo(pFilepath, &Info);
    if (Found) {
        Result = SafeTruncateU64ToU32(Info.size);
    }

    return Result;
}

DEBUG_PLATFORM_FREE_FILE_MEMORY(DEBUGPlatformFreeFileMemory)
{
    SDL_free(pMemory);
}

DEBUG_PLATFORM_READ_ENTIRE_FILE(DEBUGPlatformReadEntireFile)
{
    debug_read_file_result Result = {};

    size_t Size = 0;
    void *pContents = SDL_LoadFile(pFilename, &Size);
    if (pContents) {
        Result.Contents = pContents;
        Result.ContentsSize = SafeTruncateU64ToU32(Size);
    }

    return Result;
}

DEBUG_PLATFORM_WRITE_ENTIRE_FILE(DEBUGPlatformWriteEntireFile)
{
    mem_idx BytesWritten = 0;

    b32 Saved = SDL_SaveFile(pFilepath, pWriteHere, BufferSize);
    if (Saved) {
        BytesWritten = BufferSize;
    }

    return BytesWritten;
}

DEBUG_PLATFORM_READ_FILE_INTO(DEBUGPlatformReadFileInto)
{
    u32 Result = 0;

    SDL_IOStream *pFile = SDL_IOFromFile(pFilepath, "rb");
    if (!pFile) {
        return Result;
    }

    Sint64 FileSize = SDL_GetIOSize(pFile);
    b32 SizeKnown = (FileSize >= 0);
    b32 Fits = SizeKnown && ((u64)FileSize <= DestSize);
    if (Fits) {
        size_t BytesRead = SDL_ReadIO(pFile, pDest, (size_t)FileSize);
        if (BytesRead == (size_t)FileSize) {
            Result = (u32)BytesRead;
        }
    }

    SDL_CloseIO(pFile);
    return Result;
}

// SDL reports time in nanoseconds since 1970. The game only checks whether
//      a time changed, so the unit doesn't matter
static u64
SDLGetPathWriteTime(char *pPath)
{
    u64 Result = 0;
    SDL_PathInfo Info;
    b32 Found = SDL_GetPathInfo(pPath, &Info);
    if (Found) {
        Result = (u64)Info.modify_time;
    }

    return Result;
}

DEBUG_PLATFORM_GET_FILE_WRITE_TIME(DEBUGPlatformGetFileWriteTime)
{
    u64 Result = SDLGetPathWriteTime(pFilename);
    return Result;
}

DEBUG_PLATFORM_GET_DIR_WRITE_TIME(DEBUGPlatformGetDirWriteTime)
{
    u64 Result = SDLGetPathWriteTime(pDirname);
    return Result;
}

struct sdl_dir_listing
{
    u8 *pCursor;
    u8 *pEnd;
    int Count;
    b32 Overflowed;
};

static SDL_EnumerationResult SDLCALL
SDLAddDirEntry(void *pUserData, const char *pDirname, const char *pFilename)
{
    sdl_dir_listing *pListing = (sdl_dir_listing *)pUserData;

    // Skip hidden files, e.g., ".DS_Store" or "._tile.bmp" on mac
    b32 IsHidden = (pFilename[0] == '.');
    if (IsHidden) {
        return SDL_ENUM_CONTINUE;
    }

    size_t NameLen = SDL_strlen(pFilename);
    size_t ExtensionLen = 4;
    if (NameLen <= ExtensionLen) {
        return SDL_ENUM_CONTINUE;
    }

    const char *pExtension = pFilename + NameLen - ExtensionLen;
    b32 IsBmp = (SDL_strcasecmp(pExtension, ".bmp") == 0);
    if (!IsBmp) {
        return SDL_ENUM_CONTINUE;
    }

    // +1 for the null terminator that separates packed names
    size_t BytesNeeded = NameLen + 1;
    size_t BytesLeft = (size_t)(pListing->pEnd - pListing->pCursor);
    if (BytesNeeded > BytesLeft) {
        return SDL_ENUM_SUCCESS;
    }

    SDL_memcpy(pListing->pCursor, pFilename, BytesNeeded);
    pListing->pCursor += BytesNeeded;
    ++pListing->Count;

    return SDL_ENUM_CONTINUE;
}

DEBUG_PLATFORM_GET_LIST_OF_DIR_CONTENTS(DEBUGPlatformGetListOfDirContents)
{
    sdl_dir_listing Listing = {};
    Listing.pCursor = pGamePackedFilenames->Data;
    Listing.pEnd = pGamePackedFilenames->Data + pGamePackedFilenames->Size;

    b32 Listed = SDL_EnumerateDirectory(pDirName, SDLAddDirEntry, &Listing);

    // Same behavior as the old layers for now: report 0 on failure or 
    //      overflow. Giving "too many" its own result is a planned fix.
    if (Listed == false || Listing.Overflowed) {
        *pNumFilesFound = 0;
        return;
    }

    *pNumFilesFound = Listing.Count;
}

static void
DrawTestPattern(game_offscreen_buffer *pBuf, int XOffset)
{
    u8 *pRow = (u8 *)pBuf->pMemory;
    for (int Y = 0; Y < pBuf->Height; ++Y) {
        u32 *pPixel = (u32 *)pRow;
        for (int X = 0; X < pBuf->Width; ++X) {
            u32 Color;
            b32 InChecker = (X < 200) && (Y < 200);
            if (InChecker) {
                b32 IsWhite = ((X + Y) % 2) == 0;
                Color = IsWhite ? 0xFFFFFFFF : 0xFF000000;
            }
            else {
                u8 Blue = (u8)(X + XOffset);
                u8 Green = (u8)Y;
                u32 GreenBits = (u32)Green << 8;
                Color = GreenBits | Blue;
            }
            *pPixel = Color;
            ++pPixel;
        }
        pRow += pBuf->Pitch;
    }
}

// temp test to exercise each service once. run with data/ as the
//      working dir
static void
TestPlatformServices(void)
{
    DebugOutput("DebugOutput works: %d + %d = %d", 2, 2, 4);

    u8 NameStorage[4096];
    buffer Names = {};
    Names.Size = sizeof(NameStorage);
    Names.Data = NameStorage;
    int NumFiles = 0;
    DEBUGPlatformGetListOfDirContents(&Names, "tiles", &NumFiles);
    DebugOutput("tiles/ holds %d .bmp files", NumFiles);

    char *pName = (char *)Names.Data;
    for (int i = 0; i < NumFiles; ++i) {
        DebugOutput("  %s", pName);
        size_t NameLen = SDL_strlen(pName);
        pName += NameLen + 1;
    }

    if (NumFiles > 0) {
        char pPath[256];
        char *pFirstName = (char *)Names.Data;
        SDL_snprintf(pPath, sizeof(pPath), "tiles/%s", pFirstName);

        u32 Size = DEBUGPlatformGetFileSize(pPath);
        debug_read_file_result File = DEBUGPlatformReadEntireFile(pPath);
        u64 FileTime = DEBUGPlatformGetFileWriteTime(pPath);
        DebugOutput("%s: size %u, read %u bytes, write time %llu",
                    pPath, Size, File.ContentsSize, FileTime);
        DEBUGPlatformFreeFileMemory(File.Contents);
    }

    u64 DirTime = DEBUGPlatformGetDirWriteTime("tiles");
    DebugOutput("tiles/ write time %llu", DirTime);

    char pMessage[] = "round trip";
    u32 MessageSize = sizeof(pMessage);
    mem_idx Written = DEBUGPlatformWriteEntireFile("sdl_test.tmp", MessageSize, pMessage);

    u32 Written32 = (u32)Written;
    char pReadBack[64] = {};
    u32 ReadCount = DEBUGPlatformReadFileInto("sdl_test.tmp", sizeof(pReadBack), pReadBack);
    DebugOutput("wrote %u bytes, read back %u: \"%s\"", Written32, ReadCount, pReadBack);
    SDL_RemovePath("sdl_test.tmp");
}

int
main(int ArgCount, char **Args)
{
    bool InitOk = SDL_Init(SDL_INIT_VIDEO);
    assert(InitOk && "SDL_Init failed");

    SDL_Window *pWindow = SDL_CreateWindow("Tufty", 
                                          FramebufWidth, FramebufHeight, 
                                          SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    assert(pWindow && "SDL_CreateWindow failed");

    // Window sizes are in "window units", which aren't always pixels
    //      (Retina: 1 unit = 2 pixels). Size the window so its drawable
    //      area is exactly 1920 x 1080 real pixels
    f32 PixelDensity = SDL_GetWindowPixelDensity(pWindow);
    int WindowWidth = (int)(FramebufWidth / PixelDensity);
    int WindowHeight = (int)(FramebufHeight / PixelDensity);
    SDL_SetWindowSize(pWindow, WindowWidth, WindowHeight);
    SDL_SetWindowPosition(pWindow, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_ShowWindow(pWindow);
    SDL_SyncWindow(pWindow);

    SDL_Renderer *pRenderer = SDL_CreateRenderer(pWindow, NULL);
    assert(pRenderer && "SDL_CreateRenderer failed");

    b32 VSyncOk = SDL_SetRenderVSync(pRenderer, 1);
    assert(VSyncOk && "SDL_SetRenderVSync failed");

    b32 PresentationOk = SDL_SetRenderLogicalPresentation(pRenderer,
                                                          FramebufWidth,
                                                          FramebufHeight,
                                                          SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    assert(PresentationOk && "SDL_SetRenderLogicalPresentation failed");

    SDL_Texture *pTexture = SDL_CreateTexture(pRenderer,
                                              SDL_PIXELFORMAT_XRGB8888,
                                              SDL_TEXTUREACCESS_STREAMING,
                                              FramebufWidth,
                                              FramebufHeight);
    assert(pTexture && "SDL_CreateTexture failed");

    b32 ScaleModeOk = SDL_SetTextureScaleMode(pTexture, SDL_SCALEMODE_NEAREST);
    assert(ScaleModeOk && "SDL_SetTextureScaleMode failed");

    game_offscreen_buffer Framebuf = {};
    Framebuf.Width = FramebufWidth;
    Framebuf.Height = FramebufHeight;
    Framebuf.BytesPerPixel = FramebufBytesPerPixel;
    Framebuf.Pitch = FramebufWidth * FramebufBytesPerPixel;
    mem_idx FramebufSize = (mem_idx)Framebuf.Pitch * Framebuf.Height;
    Framebuf.pMemory = SDL_calloc(1, FramebufSize);
    assert(Framebuf.pMemory && "framebuffer allocation failed");

    int PixelWidth = 0;
    int PixelHeight = 0;
    SDL_GetWindowSizeInPixels(pWindow, &PixelWidth, &PixelHeight);
    const char *pRendererName = SDL_GetRendererName(pRenderer);
    SDL_Log("renderer: %s | pixel density: %.2f", pRendererName, PixelDensity);
    SDL_Log("window: %dx%d units = %dx%d pixels", WindowWidth, WindowHeight, PixelWidth, PixelHeight);
    TestPlatformServices();

    int XOffset = 0;
    GlobalRunning = true;
    while (GlobalRunning) {
        SDL_Event Event;
        while (SDL_PollEvent(&Event)) {
            if (Event.type == SDL_EVENT_QUIT) {
                GlobalRunning = false;
            }
        }
        DrawTestPattern(&Framebuf, XOffset);
        ++XOffset;

        SDL_UpdateTexture(pTexture, NULL, Framebuf.pMemory, Framebuf.Pitch);
        SDL_RenderClear(pRenderer);
        SDL_RenderTexture(pRenderer, pTexture, NULL, NULL);
        SDL_RenderPresent(pRenderer);
    }

    SDL_free(Framebuf.pMemory);
    SDL_DestroyTexture(pTexture);
    SDL_DestroyRenderer(pRenderer);
    SDL_DestroyWindow(pWindow);
    SDL_Quit();

    return 0;
}
