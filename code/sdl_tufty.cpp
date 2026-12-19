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
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_loadso.h>
#include <SDL3/SDL_mouse.h>

#include "tufty_platform.h"

static b32 GlobalRunning;
static b32 GlobalPause;

static const int FramebufWidth = 1920;
static const int FramebufHeight = 1080;
static const int FramebufBytesPerPixel = 4;

// @PlatformServicesBegin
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
        pListing->Overflowed = true;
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

DEBUG_PLATFORM_GET_FILE_PATH_FROM_DIALOG(DEBUGPlatformGetFilepathFromDialog)
{
    return 0;
}
// @PlatformServicesEnd

// @PlatformProfBegin
static u64
ReadCpuTimer(void)
{
#if defined(__x86_64__) || defined(_M_X64)
    u64 Result = __builtin_ia32_rdtsc();
#elif defined(__aarch64__)
    u64 Result = __builtin_arm_rsr64("cntvct_el0");
#else
#error "ReadCpuTimer: unsupported Cpu"
#endif
    return Result;
}

static u64
EstimateCpuTimerFreq(void)
{
    u64 Result = 0;
    u64 MsToWait = 100;
    u64 OsFreq = SDL_GetPerformanceFrequency();
    u64 OsWaitTime = OsFreq * MsToWait / 1000;
    
    u64 CpuStart = ReadCpuTimer();
    u64 OsStart = SDL_GetPerformanceCounter();
    u64 OsElapsed = 0;
    while (OsElapsed < OsWaitTime) {
        u64 OsNow = SDL_GetPerformanceCounter();
        OsElapsed = OsNow - OsStart;
    }
    u64 CpuEnd = ReadCpuTimer();
    u64 CpuElapsed = CpuEnd - CpuStart;

    if (OsElapsed) {
        Result = CpuElapsed * OsFreq / OsElapsed;
    }

    return Result;
}

// Platform layer's profile anchors are 0-2047
#define PROFILE_ANCHORS_BASE 0
#define PROFILE_ANCHORS_LIMIT 2047
#define PROFILER 1
#include "prof.h"
#include "prof_report.h"
static global_shared_prof_data gSharedProfData = {};
// @PlatformProfEnd

// @PlatformMemoryBegin
#if SDL_PLATFORM_WINDOWS
    extern "C" __declspec(dllimport) void * __stdcall
    VirtualAlloc(void *pAddress, size_t Size, unsigned long AllocationType, unsigned long Protect);
    static const unsigned long Win32MemCommit = 0x1000;
    static const unsigned long Win32MemReserve = 0x2000;
    static const unsigned long Win32PageReadWrite = 0x04;
#else
    #include <sys/mman.h>
#endif

// For internal builds we put game memory at a fixed address,
//      so pointers into it are the same on every run.
// Note both OS calls below ask for memory already zeroed.
static void *
SDLAllocateGameMemory(mem_idx Size)
{
#if TUFTY_INTERNAL
    void *pBaseAddress = (void *)Terabytes(2);
#else
    void *pBaseAddress = (void *)0;
#endif

#if SDL_PLATFORM_WINDOWS
    unsigned long AllocationType = Win32MemReserve | Win32MemCommit;
    void *pResult = VirtualAlloc(pBaseAddress, Size, AllocationType, Win32PageReadWrite);
#else
    void *pResult = mmap(pBaseAddress, Size, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANON, -1, 0);
    if (pResult == MAP_FAILED) {
        pResult = 0;
    }
#endif

    return pResult;
}
// @PlatformMemoryEnd

// @PlatformDllBegin
struct sdl_game_code
{
    SDL_SharedObject *pLibrary;
    u64 LastWriteTime;

    // Either can be 0 if loading failed so must check before calling
    game_update_and_render *fpUpdateAndRender;
    game_get_sound_samples *fpGetSoundSamples;
};

#if SDL_PLATFORM_WINDOWS
    static const char *pGameCodeName = "tufty.dll";
    static const char *pTempGameCodeName = "tufty_temp.dll";
#else
    static const char *pGameCodeName = "tufty.dylib";
    static const char *pTempGameCodeName = "tufty_temp.dylib";
#endif

// Builds a path to a file sitting next to the executable in build/
static void
SDLBuildExePath(const char *pFilename, char *pDest, int DestSize)
{
    const char *pBasepath = SDL_GetBasePath();
    assert(pBasepath && "SDL_GetBasePath failed");
    SDL_snprintf(pDest, DestSize, "%s%s", pBasepath, pFilename);
}

static sdl_game_code
SDLLoadGameCode(char *pSourcepath, char *pTemppath)
{
    sdl_game_code Result = {};

    Result.LastWriteTime = SDLGetPathWriteTime(pSourcepath);

    // Load a copy so the compiler can overwrite the original while
    //      the game is running
    b32 Copied = SDL_CopyFile(pSourcepath, pTemppath);
    if (!Copied) {
        SDL_Log("couldn't copy %s: %s", pSourcepath, SDL_GetError());
        return Result;
    }

    Result.pLibrary = SDL_LoadObject(pTemppath);
    if (!Result.pLibrary) {
        SDL_Log("couldn't load %s: %s", pTemppath, SDL_GetError());
        return Result;
    }

    SDL_FunctionPointer fpUpdateAndRender = SDL_LoadFunction(Result.pLibrary, "GameUpdateAndRender");
    SDL_FunctionPointer fpGetSoundSamples = SDL_LoadFunction(Result.pLibrary, "GameGetSoundSamples");

    // Only accept the code if both functions are there.
    if (fpUpdateAndRender && fpGetSoundSamples) {
        Result.fpUpdateAndRender = (game_update_and_render *)fpUpdateAndRender;
        Result.fpGetSoundSamples = (game_get_sound_samples *)fpGetSoundSamples;
    }

    return Result;
}
// @PlatformDllEnd

// @PlatformInputBegin
static void
SDLProcessButton(game_button_state *pNewState, b32 IsDown)
{
    if (pNewState->EndedDown != IsDown) {
        pNewState->EndedDown = IsDown;
        ++pNewState->HalfTransitionCount;
    }
}

static void
SDLPrepareInput(game_input *pNewInput, game_input *pOldInput)
{
    game_controller_input *pOldKeyboard = GetController(pOldInput, 0);
    gam_controller_input *pNewKeyboard = GetController(pNewInput, 0);
    *pNewKeyboard = {};
    pNewKeyboard->IsConnected = true;
    int ButtonCount = (int)ArrayCount(pNewKeyboard->Buttons);
    for (int i = 0; i < ButtonCount; ++i) {
        b32 WasDown = pOldKeyboard->Buttons[i].EndedDown;
        pNewKeyboard->Buttons[i].EndedDown = WasDown;
    }

    game_mouse_input *pOldMouse = &pOldInput->Mouse;
    game_mouse_input *pNewMouse = &pNewInput->Mouse;
    *pNewMouse = {};
    int MouseButtonCount = (int)ArrayCount(pNewMouse->Buttons);
    for (int i = 0; i < MouseButtonCount; ++i) {
        b32 WasDown = pOldMouse->Buttons[i].EndedDown;
        pNewMouse->Buttons[i].EndedDown = WasDown;
    }

    dev_keys *pOldDevKeys = &pOldInput->DevKeys;
    dev_keys *pNewDevKeys = &pNewInput->DevKeys;
    *pNewDevKeys = {};
    int DevKeyCount = (int)ArrayCount(pNewDevKeys->Keys);
    for (int i = 0; i < DevKeyCount; ++i) {
        b32 WasDown = pOldDevKeys->Keys[i].EndedDown;
        pNewDevKeys->Keys[i].EndedDown = WasDown;
    }
}



// @PlatformInputEnd

int
main(int ArgCount, char **Args)
{
    pgSharedProfData = &gSharedProfData;
    BeginProfile();

    u64 CpuTimerFreq = EstimateCpuTimerFreq();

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

    // Passing 1 below means present with every vertical refresh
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

    SDL_DisplayID Display = SDL_GetDisplayForWindow(pWindow);
    const SDL_DisplayMode *pMode = SDL_GetCurrentDisplayMode(Display);
    f32 RefreshHz = 60.0f;
    if (pMode && (pMode->refresh_rate > 0.0f)) {
        RefreshHz = pMode->refresh_rate;
    }
    f32 TargetSecondsPerFrame = 1.0f / RefreshHz;

    game_memory GameMemory = {};
    GameMemory.PermanentStorageSize = Megabytes(64);
    GameMemory.TransientStorageSize = Gigabytes(1);
    GameMemory.pgSharedProfData = &gSharedProfData;
    GameMemory.fpDEBUGPlatformFreeFileMemory = DEBUGPlatformFreeFileMemory;
    GameMemory.fpDEBUGPlatformReadEntireFile = DEBUGPlatformReadEntireFile;
    GameMemory.fpDEBUGPlatformWriteEntireFile = DEBUGPlatformWriteEntireFile;
    GameMemory.fpDEBUGPlatformGetFileSize = DEBUGPlatformGetFileSize;
    GameMemory.fpDEBUGPlatformReadFileInto = DEBUGPlatformReadFileInto;
    GameMemory.fpDEBUGPlatformGetFileWriteTime = DEBUGPlatformGetFileWriteTime;
    GameMemory.fpDEBUGPlatformGetDirWriteTime = DEBUGPlatformGetDirWriteTime;
    GameMemory.fpDEBUGPlatformGetListOfDirContents = DEBUGPlatformGetListOfDirContents;
    GameMemory.fpDEBUGPlatformGetFilepathFromDialog = DEBUGPlatformGetFilepathFromDialog;
    GameMemory.fpDebugOutput = DebugOutput;
    GameMemory.fpDEBUGReadCpuTimer = ReadCpuTimer;

    mem_idx TotalSize = GameMemory.PermanentStorageSize + GameMemory.TransientStorageSize;
    void *pGameMemoryBlock = SDLAllocateGameMemory(TotalSize);
    assert(pGameMemoryBlock && "game memory allocation failed");
    GameMemory.pPermanentStorage = pGameMemoryBlock;
    GameMemory.pTransientStorage = (u8 *)pGameMemoryBlock + GameMemory.PermanentStorageSize;

    char SourceGameCodePath[1024];
    char TempGameCodePath[1024];
    SDLBuildExePath(pGameCodeName, SourceGameCodePath, sizeof(SourceGameCodePath));
    SDLBuildExePath(pTempGameCodeName, TempGameCodePath, sizeof(TempGameCodePath));
    sdl_game_code Game = SDLLoadGameCode(SourceGameCodePath, TempGameCodePath);

    assert(Game.fpUpdateAndRender && "couldn't load the game code");

    SDL_Log("refresh: %.2f Hz | cpu timer: %llu Hz | memory at %p",
            RefreshHz, CpuTimerFreq, pGameMemoryBlock);

    game_input Inputs[2] = {};
    game_input *pNewInput = &Inputs[0];
    game_input *pOldInput = &Inputs[1];

    u64 LastCounter = ReadCpuTimer();

    //@PlatformGameLoopBegin
    GlobalRunning = true;
    while (GlobalRunning) {
        SDL_Event Event;
        while (SDL_PollEvent(&Event)) {
            if (Event.type == SDL_EVENT_QUIT) {
                GlobalRunning = false;
            }
        }
        pNewInput->dtForFrame = TargetSecondsPerFrame;
        pNewInput->CpuTimerReading = ReadCpuTimer();
        Game.fpUpdateAndRender(&GameMemory, pNewInput, &Framebuf);

        SDL_UpdateTexture(pTexture, NULL, Framebuf.pMemory, Framebuf.Pitch);
        SDL_RenderClear(pRenderer);
        SDL_RenderTexture(pRenderer, pTexture, NULL, NULL);
        SDL_RenderPresent(pRenderer);

        u64 EndCounter = ReadCpuTimer();
        u64 FrameTicks = EndCounter - LastCounter;
        pOldInput->Fps = (f32)CpuTimerFreq / (f32)FrameTicks;
        LastCounter = EndCounter;

        game_input *pTemp = pNewInput;
        pNewInput = pOldInput;
        pOldInput = pTemp;
    }
    //@PlatformGameLoopEnd

    EndAndPrintProfile();

    SDL_free(Framebuf.pMemory);
    SDL_DestroyTexture(pTexture);
    SDL_DestroyRenderer(pRenderer);
    SDL_DestroyWindow(pWindow);
    SDL_Quit();

    return 0;
}
